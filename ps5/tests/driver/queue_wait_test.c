/* SPDX-FileCopyrightText: 2026 Press5elect
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
 *
 * Crux2 - how far the driver says the GPU is, and how soon a wait for it ends: radv_ps5_queue_poll and the waits as they
 * stand in the driver (run-driver-tests.sh cuts them out into wait.c), beside a thread that plays the GPU. "Done" said
 * too early gives memory away that the GPU still reads (Mesa patch 0026); a wait may end late by a share of its own
 * length only (0027). The poll's cases are Cemu-PS5's (ps5/tests/driver/queue_poll_test.c). */
#define _GNU_SOURCE
#include <inttypes.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#define p_atomic_read(p) __atomic_load_n(p, __ATOMIC_ACQUIRE)
#define p_atomic_set(p, v) __atomic_store_n(p, v, __ATOMIC_RELEASE)
static uint64_t cmpxchg(uint64_t *p, uint64_t old, uint64_t new)
{
   __atomic_compare_exchange_n(p, &old, new, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
   return old;
}
#define p_atomic_cmpxchg cmpxchg
#define MIN2(a, b) ((a) < (b) ? (a) : (b))
#define CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))
typedef pthread_once_t once_flag;
#define ONCE_FLAG_INIT PTHREAD_ONCE_INIT
#define call_once pthread_once
#define debug_get_num_option(name, value) (value)
static uint64_t os_time_get_nano(void)
{
   struct timespec t;
   clock_gettime(CLOCK_MONOTONIC, &t);
   return (uint64_t)t.tv_sec * 1000000000 + (uint64_t)t.tv_nsec;
}
static void radv_ps5_sleep_us(unsigned us) { usleep(us); }

struct radv_ps5_queue {
   volatile uint32_t *marker;
   uint64_t submitted_seq, completed_seq;
};

/* The driver evicts the marker's line before it reads it: where the polling thread is held up here. */
static void (*held_up)(void);
static void radv_ps5_cpu_flush(const void *address, size_t bytes)
{
   (void)address, (void)bytes;
   if (held_up)
      held_up();
}

#include "wait.c"

static volatile uint32_t marker;
static struct radv_ps5_queue queue = {.marker = &marker};
static int failed;

static void check(bool ok, const char *what, uint64_t got)
{
   printf("queue wait: %s: %s (%" PRIu64 ")\n", what, ok ? "ok" : "FAILED", got);
   failed |= !ok;
}

static void at(uint64_t submitted, uint64_t completed)
{
   queue.submitted_seq = submitted;
   queue.completed_seq = completed;
   marker = (uint32_t)completed;
}

static void another_submission_runs(void)
{
   p_atomic_set(&queue.submitted_seq, queue.submitted_seq + 1);
   marker = (uint32_t)queue.submitted_seq;
}

static bool stop;
static void *submitter(void *unused)
{
   (void)unused;
   for (uint64_t seq = 1001; !p_atomic_read(&stop); seq++) {
      p_atomic_set(&queue.submitted_seq, seq);
      marker = (uint32_t)seq;
   }
   return NULL;
}

static unsigned gpu_us;
static uint64_t gpu_done_at;
static void *gpu(void *unused)
{
   (void)unused;
   const uint64_t until = os_time_get_nano() + gpu_us * UINT64_C(1000);
   while (os_time_get_nano() < until)
      ;
   p_atomic_set(&gpu_done_at, os_time_get_nano());
   marker = (uint32_t)queue.submitted_seq;
   return NULL;
}

/* The median time a wait ends after a GPU that takes this long. */
static uint64_t late_us(unsigned us)
{
   uint64_t late[21];
   for (int i = 0; i < 21; i++) {
      at(queue.submitted_seq + 1, queue.submitted_seq);
      gpu_us = us;
      pthread_t thread;
      pthread_create(&thread, NULL, gpu, NULL);
      const bool done = radv_ps5_queue_wait_seq(&queue, queue.submitted_seq, UINT64_MAX);
      const uint64_t now = os_time_get_nano();
      pthread_join(thread, NULL);
      if (!done || now < gpu_done_at)
         return UINT64_MAX;
      uint64_t value = (now - gpu_done_at) / 1000;
      int j = i;
      for (; j > 0 && late[j - 1] > value; j--)
         late[j] = late[j - 1];
      late[j] = value;
   }
   return late[10];
}

int main(void)
{
   at(100, 97);
   uint64_t got = radv_ps5_queue_poll(&queue);
   check(got == 97, "the marker's submission", got);

   at(UINT64_C(0x100000002), UINT64_C(0xfffffffe));
   got = radv_ps5_queue_poll(&queue);
   check(got == UINT64_C(0xfffffffe), "the low 32 bits went round, the GPU not yet", got);

   at(100, 100);
   held_up = another_submission_runs;
   got = radv_ps5_queue_poll(&queue);
   held_up = NULL;
   check(got == 100 || got == 101, "a submission made and run while the poll was held up", got);
   p_atomic_set(&queue.submitted_seq, queue.submitted_seq + 5);
   got = radv_ps5_queue_poll(&queue);
   check(got == 101, "five more submissions the GPU has not run", got);

   at(1000, 1000);
   pthread_t thread;
   pthread_create(&thread, NULL, submitter, NULL);
   uint64_t early = 0;
   for (int i = 0; i < 10000000 && !early; i++) {
      got = radv_ps5_queue_poll(&queue);
      if (got > p_atomic_read(&queue.submitted_seq))
         early = got;
   }
   p_atomic_set(&stop, true);
   pthread_join(thread, NULL);
   check(!early, "never past what was submitted, beside a thread that submits", early);

   at(2001, 2000);
   const uint64_t begin = os_time_get_nano();
   const bool done = radv_ps5_queue_wait_seq(&queue, 2001, begin + 5000000);
   got = (os_time_get_nano() - begin) / 1000;
   check(!done && got >= 5000, "a wait gives up at its deadline, us", got);

   got = late_us(3000);
   check(got < 500, "a wait of 3 ms ends soon after the GPU, us late", got);
   got = late_us(8000);
   check(got < 900, "a wait of 8 ms ends soon after the GPU, us late", got);
   return failed;
}
