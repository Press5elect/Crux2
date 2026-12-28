// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
// Crux2 - the console side of the port.

#include "ps5_platform.h"
#include "ps5_priority.h"

#include "ps5_open_up.h"
#include "ps5_logs.h"

#include "platform.h"
#include "ps5_vfs.h"

#include "../elevation/elevation.hpp"

#include "common/FileSystem.h"
#include "common/Path.h"
#include "common/StringUtil.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

extern "C" {
int sceSystemServiceLoadExec(const char* path, const char* const* argv);
int sceKernelUsleep(unsigned microseconds);
int sceKernelSendNotificationRequest(unsigned device, void* request, size_t size, int blocking);
int sceKernelDebugOutText(int channel, const char* text);
int sceSystemServiceHideSplashScreen(void);
int sceSystemServiceGetStatus(void* status);
}

namespace {

constexpr char TITLE_ID[] = "PPSA99249";
constexpr char SANDBOX_DIR[] = "/app0";
constexpr char DATA_DIR[] = "/data/crux2";

// Fixed storage: these are read by the crash report, in a signal handler.
char s_title_dir[128] = "/app0";
char s_ca_bundle[192] = "/app0/resources/cacert.pem";
int s_log_fd = -1;
double s_start_time = 0.0;

bool s_wants_usb = true;
bool s_elevated = false;
elevation::Status s_elevation_status = elevation::Status::unavailable;
bool s_elevation_tried = false;

bool Exists(const char* path)
{
  struct stat st;
  return (stat(path, &st) == 0);
}

// [PS5] USBDrives in inis/PCSX2.ini, read by hand: the settings are loaded long after the one moment
// the sandbox can be left (before the process has a second thread). A file named usb-off.txt in
// the title folder says no as well, for when the interface cannot be reached to change the setting.
//
// The ini the host loads (PS5Host::InitializeConfig): inis/PCSX2.ini of the folder outside the title
// folder when there is one (OutsideFolder), the title folder's otherwise. `outside` is that folder
// or null/empty for none.
void SettingsIniPath(char* path, size_t size, const char* title_dir, const char* outside)
{
  std::snprintf(path, size, "%s/inis/PCSX2.ini", (outside && outside[0]) ? outside : title_dir);
}

// The outside folder as far as it can be known before the sandbox is left: /data/crux2 when it is a
// folder that can be written to (a USB drive's crux2-data cannot be seen yet).
const char* EarlyOutsideFolder()
{
  struct stat st;
  if (stat(DATA_DIR, &st) == 0 && S_ISDIR(st.st_mode) && access(DATA_DIR, W_OK | X_OK) == 0)
    return DATA_DIR;
  return nullptr;
}

bool ReadWantsUSB(const char* title_dir)
{
  char path[256];
  std::snprintf(path, sizeof(path), "%s/usb-off.txt", title_dir);
  if (Exists(path))
    return false;

  SettingsIniPath(path, sizeof(path), title_dir, EarlyOutsideFolder());
  FILE* const fp = std::fopen(path, "r");
  if (!fp)
    return true;

  bool wanted = true;
  bool in_section = false;
  char line[512];
  while (std::fgets(line, sizeof(line), fp))
  {
    const std::string_view text = StringUtil::StripWhitespace(std::string_view(line));
    if (text.empty())
      continue;
    if (text.front() == '[')
    {
      in_section = (text == "[PS5]");
      continue;
    }
    if (!in_section)
      continue;

    const size_t equals = text.find('=');
    if (equals == std::string_view::npos)
      continue;
    if (StringUtil::StripWhitespace(text.substr(0, equals)) == "USBDrives")
    {
      const std::string_view value = StringUtil::StripWhitespace(text.substr(equals + 1));
      wanted = !(value == "false" || value == "False" || value == "0");
    }
  }
  std::fclose(fp);
  return wanted;
}

const char* ElevationStatusText(elevation::Status status)
{
  if (!s_elevation_tried)
    return "not asked for";

  switch (status)
  {
    case elevation::Status::ok:
      return "granted";
    case elevation::Status::ok_unbalanced:
      return "granted the old way (the helper's root was not the console's: Crux2's exit releases two references to the console's root it never took)";
    case elevation::Status::invalid_request:
      return "the helper refused the request";
    case elevation::Status::unsupported_version:
      return "the helper is of another protocol version";
    case elevation::Status::unsupported_capability:
      return "the helper does not know the capability";
    case elevation::Status::target_mismatch:
      return "the helper was built for another title ID";
    case elevation::Status::unavailable:
      return "sandbox-elevator.elf is missing, or the kernel state is not available to the helper";
    case elevation::Status::prepare_failed:
      return "the credentials could not be prepared";
    case elevation::Status::apply_failed:
      return "the change failed and was undone";
    case elevation::Status::rollback_failed:
      return "the change failed and could not be undone";
    case elevation::Status::transport_error:
      return "no answer on port 9021: no payload loader (elfldr) runs, or the helper does not know this firmware (it knows 1.00 to 14.42)";
    case elevation::Status::protocol_error:
      return "the helper's answer was not understood";
  }
  return "unknown";
}

bool IsTitleFolder(const char* directory)
{
  char probe[224];
  std::snprintf(probe, sizeof(probe), "%s/eboot.bin", directory);
  if (!Exists(probe))
    return false;
  std::snprintf(probe, sizeof(probe), "%s/sce_sys/param.json", directory);
  return Exists(probe);
}

// Where the title's folder is now. Inside the sandbox it is /app0. Outside it (the helper has
// replaced the process's root with the console's), /app0 is gone and the folder is wherever it was
// installed: /data/homebrew/<TITLE_ID> for a title started by ShadowMount, else the sandbox's own
// mount of it.
bool FindTitleFolder(char* out, size_t size)
{
  static constexpr const char* candidates[] = {
    "/app0",
    "/data/homebrew/PPSA99249",
    "/mnt/sandbox/PPSA99249_000/app0",
    "/user/app/PPSA99249",
    "/mnt/ext0/homebrew/PPSA99249",
    "/mnt/ext1/homebrew/PPSA99249",
    "/mnt/usb0/homebrew/PPSA99249",
    "/mnt/usb1/homebrew/PPSA99249",
  };
  for (const char* const candidate : candidates)
  {
    if (IsTitleFolder(candidate))
    {
      std::snprintf(out, size, "%s", candidate);
      return true;
    }
  }
  return false;
}

void VFSLog(const char* line)
{
  ps5px_log("%s", line);
}

constexpr char NETWORK_CFG_TEMPLATE[] =
  "# Crux2 - games on network shares (SMB or NFS).\n"
  "#\n"
  "# One \"path\" line for each folder of games: server/share/folder, with the server given by\n"
  "# its IP address (do not rely on a name being looked up on the console). Remove the # in\n"
  "# front of the example and put your own address there. Each folder then appears in the game\n"
  "# list, and in the file browser as /smb/<the folder's name>.\n"
  "#\n"
  "# For an open share leave user = guest and the password empty; otherwise give the account\n"
  "# on the NAS or PC. The share is only read. Restart Crux2 after changing this file.\n"
  "\n"
  "# path = 192.168.1.10/Games/PS2\n"
  "user = guest\n"
  "password =\n"
  "\n"
  "# NFS shares (a NAS or a Linux PC): an nfs:// line, export and folder after the address. uid and\n"
  "# gid are the account the NAS is asked as (1000 when not given).\n"
  "# path = nfs://192.168.1.10/volume1/games/ps2\n"
  "# uid = 1000\n"
  "# gid = 1000\n";

// ---- the boot log kept in memory (from OGBox 0.0.7) -----------------------------------------
//
// [PS5] LogMode in inis/PCSX2.ini (Settings > Debug > Log > Boot log, read here by hand: the log
// starts long before the settings are loaded): "always" writes every line to crux2-boot.log as it
// is logged, as before; anything else (the default) keeps the session's lines in memory (its first
// 512 KiB and its last 8 MiB) and writes them only when something goes wrong (ps5px_log_keep: a
// crash, a fatal error, a game that did not start, 15 s without a new frame while a game runs, the
// log page's "Save the log"); from then on the session's lines go to the file as before. A file
// named log-always.txt (or watchdog.txt, whose watchdog looks at the file growing) in the title
// folder is "always" too. Fixed storage: the crash report writes it out from a signal handler.
std::atomic<bool> s_log_memory{false};
pthread_mutex_t s_log_lock = PTHREAD_MUTEX_INITIALIZER;
PS5Logs::MemoryLog<size_t(512) << 10, size_t(8) << 20> s_memory_log;
int s_pipe_read = -1; // standard error's pipe, read by a thread of its own while the log is in memory

// A piece of the boot log, by the way the log goes now.
void LogWrite(const char* data, size_t length)
{
  if (s_log_memory.load(std::memory_order_acquire))
  {
    pthread_mutex_lock(&s_log_lock);
    if (s_log_memory.load(std::memory_order_relaxed))
    {
      s_memory_log.Put(data, length);
      pthread_mutex_unlock(&s_log_lock);
      return;
    }
    pthread_mutex_unlock(&s_log_lock);
  }
  // (Not under the lock: a crash handler logs from a signal, and a lock the interrupted thread
  // holds would never be let go. A line can land just before the memory log's, no more.)
  if (s_log_fd >= 0)
    (void)!write(s_log_fd, data, length);
}

// Standard error's pipe into the boot log: the graphics driver's messages are kept with the rest.
void* LogPipeMain(void*)
{
  char buffer[16384];
  for (;;)
  {
    const ssize_t got = read(s_pipe_read, buffer, sizeof(buffer));
    if (got > 0)
      LogWrite(buffer, static_cast<size_t>(got));
    else if (got == 0 || (errno != EINTR && errno != EAGAIN))
      break;
  }
  return nullptr;
}

// Whether inis/PCSX2.ini's [PS5] LogMode is "always" (read by hand, as ReadWantsUSB is).
bool ReadLogAlways(const char* title_dir, const char* outside)
{
  char path[256];
  SettingsIniPath(path, sizeof(path), title_dir, outside);
  FILE* const fp = std::fopen(path, "r");
  if (!fp)
    return false;
  bool always = false, in_section = false;
  char line[512];
  while (std::fgets(line, sizeof(line), fp))
  {
    const std::string_view text = StringUtil::StripWhitespace(std::string_view(line));
    if (!text.empty() && text.front() == '[')
    {
      in_section = (text == "[PS5]");
      continue;
    }
    const size_t equals = text.find('=');
    if (!in_section || equals == std::string_view::npos)
      continue;
    if (StringUtil::StripWhitespace(text.substr(0, equals)) == "LogMode")
      always = (StringUtil::StripWhitespace(text.substr(equals + 1)) == "always");
  }
  std::fclose(fp);
  return always;
}

// "15 s without a new frame while a game runs": the frames told by the interface
// (ps5px_log_frame), looked at once a second by a thread of its own.
std::atomic<int64_t> s_frame_ms{0};
std::atomic<bool> s_frame_game{false};

int64_t MonotonicMs()
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<int64_t>(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}

void* FrameWatchMain(void*)
{
  while (s_log_memory.load(std::memory_order_acquire))
  {
    sceKernelUsleep(1000000);
    if (s_frame_game.load(std::memory_order_acquire) && MonotonicMs() - s_frame_ms.load(std::memory_order_acquire) >= 15000)
      ps5px_log_keep("15 s went by without a new frame while a game ran");
  }
  return nullptr;
}

} // namespace

// The memory log into the file now, and the session's lines to the file from here on.
extern "C" int ps5px_log_keep(const char* why)
{
  if (!s_log_memory.load(std::memory_order_acquire) || s_log_fd < 0)
    return 0;
  pthread_mutex_lock(&s_log_lock);
  const bool was = s_log_memory.exchange(false, std::memory_order_acq_rel);
  if (was)
    s_memory_log.WriteOut(s_log_fd, why);
  pthread_mutex_unlock(&s_log_lock);
  if (!was)
    return 0;
  fsync(s_log_fd);
  ps5px_log("boot log: written to the file from here on (%s)", why ? why : "asked");
  return 1;
}

extern "C" int ps5px_log_in_memory(void)
{
  return s_log_memory.load(std::memory_order_acquire) ? 1 : 0;
}

bool PS5Platform::LogInMemory(std::string* text)
{
  if (!s_log_memory.load(std::memory_order_acquire))
    return false;
  pthread_mutex_lock(&s_log_lock);
  const bool still = s_log_memory.load(std::memory_order_relaxed);
  if (still)
    *text = s_memory_log.Text();
  pthread_mutex_unlock(&s_log_lock);
  return still;
}

extern "C" void ps5px_log_frame(int game_running)
{
  s_frame_ms.store(MonotonicMs(), std::memory_order_release);
  s_frame_game.store(game_running != 0, std::memory_order_release);
  static std::atomic<bool> s_watching{false};
  if (s_log_memory.load(std::memory_order_acquire) && !s_watching.exchange(true))
  {
    pthread_t watcher;
    if (pthread_create(&watcher, nullptr, &FrameWatchMain, nullptr) == 0)
      pthread_detach(watcher);
  }
}

extern "C" const char* ps5px_title_dir(void)
{
  return s_title_dir;
}

extern "C" const char* ps5px_ca_bundle(void)
{
  return s_ca_bundle;
}

// (The crash report's: a boot log kept in memory goes into the file first, the report after it. A
// signal handler can't wait for another thread's lock: one that is held is written over.)
extern "C" int ps5px_log_fd(void)
{
  if (s_log_fd >= 0 && s_log_memory.load(std::memory_order_acquire))
  {
    const bool locked = pthread_mutex_trylock(&s_log_lock) == 0;
    if (s_log_memory.exchange(false, std::memory_order_acq_rel))
      s_memory_log.WriteOut(s_log_fd, "Crux2 stopped (the crash report follows)");
    if (locked)
      pthread_mutex_unlock(&s_log_lock);
  }
  return s_log_fd;
}

extern "C" void ps5px_log(const char* format, ...)
{
  char text[1024];
  va_list args;
  va_start(args, format);
  std::vsnprintf(text, sizeof(text), format, args);
  va_end(args);

  char line[1100];
  int length = std::snprintf(line, sizeof(line), "[Crux2] %s\n", text);
  if (length > 0)
    (void)sceKernelDebugOutText(0, line);

  if (s_log_fd >= 0)
  {
    length = std::snprintf(line, sizeof(line), "[%8.3f] %s\n", now_seconds() - s_start_time, text);
    if (length > 0)
      LogWrite(line, std::min<size_t>(static_cast<size_t>(length), sizeof(line) - 1));
  }
}

// Called by the graphics driver of a diagnostic build (ps5/patches/mesa) at each step of its
// start-up: written at once, so the last line names the step a silent stop happened in.
extern "C" void ps5_title_breadcrumb(const char* text)
{
  ps5px_log("radv: %s", text ? text : "");
}

extern "C" void ps5px_notify(const char* message)
{
  // The console's notification request: 45 reserved bytes, then the text.
  struct NotificationRequest
  {
    unsigned char reserved[45];
    char message[3075];
  };
  NotificationRequest request;
  std::memset(&request, 0, sizeof(request));
  std::snprintf(request.message, sizeof(request.message), "Crux2\n%s", message);
  (void)sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
}

extern "C" void ps5_title_fatal(const char* message)
{
  static bool s_in_fatal = false;
  if (!s_in_fatal)
  {
    s_in_fatal = true;
    ps5px_log("FATAL: %s", message ? message : "(no message)");
    ps5px_notify(message ? message : "A fatal error stopped the emulator.");
    ps5px_log_keep("a fatal error stopped Crux2");
    if (s_log_fd >= 0)
      fsync(s_log_fd);
  }

  // The shell closes the title asynchronously: wait for it, and never return.
  (void)sceSystemServiceLoadExec("exit", nullptr);
  for (;;)
    sceKernelUsleep(100000);
}

void PS5Platform::EarlyInit()
{
  s_start_time = now_seconds();

  // USB drives are under /mnt, which a title's sandbox hides. The bundled helper, sent to the
  // payload loader on port 9021, gives this process the whole file system. This has to happen now:
  // the helper changes the process's credentials, which is only safe with one thread. (Nothing has
  // been logged yet for the same reason: klog capture starts a thread.)
  s_wants_usb = ReadWantsUSB(SANDBOX_DIR);
  if (s_wants_usb)
  {
    s_elevation_tried = true;
    s_elevation_status = elevation::request(elevation::Capability::filesystem, "/app0/sandbox-elevator.elf");
    s_elevated = (s_elevation_status == elevation::Status::ok || s_elevation_status == elevation::Status::ok_unbalanced);
  }

  // The title's folder, under whichever name reaches it now.
  const bool found = FindTitleFolder(s_title_dir, sizeof(s_title_dir));
  std::snprintf(s_ca_bundle, sizeof(s_ca_bundle), "%s/resources/cacert.pem", s_title_dir);

  // The boot log; the previous run's is kept, since a crash report is the last thing in it.
  char log_path[192], previous_path[192];
  std::snprintf(log_path, sizeof(log_path), "%s/crux2-boot.log", s_title_dir);
  std::snprintf(previous_path, sizeof(previous_path), "%s/crux2-boot.previous.log", s_title_dir);
  {
    // The builds before v0.6.0 named them pspcsx2-boot.log: the last of those becomes this run's
    // "run before" (a crash it ended in is still told), the older one goes.
    char before[192];
    std::snprintf(before, sizeof(before), "%s/pspcsx2-boot.previous.log", s_title_dir);
    (void)unlink(before);
    std::snprintf(before, sizeof(before), "%s/pspcsx2-boot.log", s_title_dir);
    if (access(log_path, F_OK) != 0)
      (void)rename(before, log_path);
    else
      (void)unlink(before);
  }
  // (The previous log goes first: a rename onto a file is not trusted on an exFAT drive.)
  (void)unlink(previous_path);
  (void)rename(log_path, previous_path);
  s_log_fd = open(log_path, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0666);
  MakePublic(log_path, false);
  MakePublic(previous_path, false);

  // Kept in memory unless the settings say "always" (above, s_log_memory): one line in the file says
  // so, the rest only if something goes wrong.
  const bool log_always = ReadLogAlways(s_title_dir, PS5Platform::OutsideFolder().c_str()) || HasFlagFile("log-always.txt") || HasFlagFile("watchdog.txt");
  if (s_log_fd >= 0 && !log_always)
  {
    static constexpr char NOTE[] = "[log: this session's log is kept in memory and written here only if something goes wrong "
                                   "(Settings > Debug > Log > Boot log)]\n";
    (void)!write(s_log_fd, NOTE, sizeof(NOTE) - 1);
    s_log_memory.store(true, std::memory_order_release);
  }

  // Standard error goes into the boot log, each line written as it is printed: what the graphics
  // driver says before a stop is then in the file. (The console refuses dup2 onto descriptor 2 to a
  // title, so the stream is moved to a second descriptor of the file; both append.) Kept in memory:
  // through a pipe a thread of its own reads into the log (and into the file once it is written).
  if (s_log_fd >= 0)
  {
    int second = -1;
    int pipe_fds[2] = {-1, -1};
    if (s_log_memory.load(std::memory_order_acquire) && pipe(pipe_fds) == 0)
    {
      s_pipe_read = pipe_fds[0];
      pthread_t reader;
      if (pthread_create(&reader, nullptr, &LogPipeMain, nullptr) == 0)
      {
        pthread_detach(reader);
        second = pipe_fds[1];
      }
      else
      {
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        s_pipe_read = -1;
      }
    }
    if (second < 0)
      second = open(log_path, O_WRONLY | O_APPEND);
    FILE* const stream = (second >= 0) ? fdopen(second, "a") : nullptr;
    if (stream)
    {
      setvbuf(stream, nullptr, _IOLBF, 0);
      stderr = stream;
    }
    else if (second >= 0)
    {
      close(second);
    }
  }

  // The shell's splash covers the title's frames until it is dismissed.
  (void)sceSystemServiceHideSplashScreen();

  const std::time_t now = std::time(nullptr);
  char when[64] = "";
  if (const std::tm* const tm = std::gmtime(&now))
    std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S UTC", tm);
  ps5px_log("Crux2 (%s) starts, %s", TITLE_ID, when);
  ps5px_log("title folder: %s", s_title_dir);
  ps5px_log("boot log: %s", s_log_memory.load(std::memory_order_acquire)
            ? "kept in memory, written only if something goes wrong (Settings > Debug > Log > Boot log)"
            : "written as it goes");
  if (!s_wants_usb)
    ps5px_log("USB drives: off ([PS5] USBDrives in inis/PCSX2.ini, or usb-off.txt)");
  else
    ps5px_log("USB drives: sandbox elevation %s (status %u, %d connection attempt(s) to port 9021)%s",
              ElevationStatusText(s_elevation_status), static_cast<unsigned>(s_elevation_status), elevation::attempts(),
              s_elevated ? "" : "; continuing inside the sandbox");

  if (!found)
  {
    // Outside the sandbox, and installed somewhere this does not know to look: nothing can be
    // loaded. The way back is to stay inside the sandbox.
    ps5_title_fatal("The title folder was not found after leaving the sandbox for USB drives. Put a file named "
                    "usb-off.txt next to eboot.bin (or install the title in /data/homebrew/PPSA99249).");
  }

  // The clock the processor runs this title at. The kernel picks a clock profile when a title
  // starts, by the SDK version the title was built with (ProsperoEden measured about 3.75 GHz with
  // version 2.00, which this title has too, and a lower profile for current retail games). A chain
  // of dependent additions takes one cycle each, so their count over the time is the clock.
  {
    double best = 0;
    for (int round = 0; round < 3; round++)
    {
      constexpr uint64_t loops = 4000000; // 8 additions each: 32 million cycles, about 10 ms
      uint64_t x = 0;
      const auto started = std::chrono::steady_clock::now();
      for (uint64_t i = 0; i < loops; i++)
      {
#if defined(__x86_64__)
        __asm__ volatile("add $1, %0\n\tadd $1, %0\n\tadd $1, %0\n\tadd $1, %0\n\t"
                         "add $1, %0\n\tadd $1, %0\n\tadd $1, %0\n\tadd $1, %0"
                         : "+r"(x));
#else
        x += 8;
        __asm__ volatile("" : "+r"(x));
#endif
      }
      const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
      if (seconds > 0)
        best = std::max(best, static_cast<double>(loops) * 8.0 / seconds / 1e9);
    }
    ps5px_log("cpu: about %.2f GHz (dependent additions, best of 3); built with SDK version 2.00, the kernel's high-frequency "
              "profile is expected (klog [BAPM] names it)", best);
  }

  // Mesa turns RADV's disk cache off in a process whose real and effective ids differ, and leaving
  // the sandbox leaves the effective group apart from the real one: no compiled shader was then
  // kept between sessions. The effective user may set its group, so the two are made the same
  // (as ProsperoEden found and does).
  {
    const unsigned uid = static_cast<unsigned>(getuid()), euid = static_cast<unsigned>(geteuid());
    const unsigned gid = static_cast<unsigned>(getgid()), egid = static_cast<unsigned>(getegid());
    const bool fixed = (egid != gid) && setegid(getgid()) == 0;
    ps5px_log("ids: uid %u, euid %u, gid %u, egid %u%s; the driver's shader cache is %s", uid, euid, gid, egid,
              egid == gid ? "" : fixed ? " (effective group set to the real one)" : " (the effective group could not be changed)",
              (geteuid() == getuid() && getegid() == getgid()) ? "on" : "off (the ids differ)");
  }

  // The graphics driver keeps its compiled shaders in the title folder, and the platform layer its
  // temporary files: both name /app0 unless told, which is not there outside the sandbox.
  char directory[192];
  std::snprintf(directory, sizeof(directory), "%s/radv-shader-cache", s_title_dir);
  setenv("MESA_SHADER_CACHE_DIR", directory, 1);
  std::snprintf(directory, sizeof(directory), "%s/tmp", s_title_dir);
  if (mkdir(directory, 0777) == 0 || errno == EEXIST)
  {
    MakePublic(directory, true);
    setenv("TMPDIR", directory, 1);
  }
}

bool PS5Platform::HasFlagFile(const char* name)
{
  char path[256];
  std::snprintf(path, sizeof(path), "%s/%s", s_title_dir, name);
  return Exists(path);
}

namespace {
struct ResourceFile
{
  const char* name;
  long long size;
};
constexpr ResourceFile RESOURCE_MANIFEST[] = {
#include "ps5_resource_manifest.inc"
};
} // namespace

unsigned PS5Platform::CheckInstall(std::string* first_missing)
{
  unsigned missing = 0, other_size = 0;
  for (const ResourceFile& file : RESOURCE_MANIFEST)
  {
    char path[512];
    std::snprintf(path, sizeof(path), "%s/resources/%s", s_title_dir, file.name);
    struct stat st;
    if (stat(path, &st) != 0)
    {
      if (missing == 0 && first_missing)
        *first_missing = file.name;
      if (++missing <= 40)
        ps5px_log("install: missing: resources/%s", file.name);
    }
    else if (static_cast<long long>(st.st_size) != file.size)
    {
      if (++other_size <= 40)
        ps5px_log("install: resources/%s is %lld bytes, the build's is %lld", file.name,
                  static_cast<long long>(st.st_size), file.size);
    }
  }

  const unsigned total = static_cast<unsigned>(sizeof(RESOURCE_MANIFEST) / sizeof(RESOURCE_MANIFEST[0]));
  ps5px_log("install: %u of %u resource files are there%s", total - missing, total,
            other_size ? " (some of another size than the build's: see above)" : "");
  return missing;
}

bool PS5Platform::IsElevated()
{
  return s_elevated;
}

bool PS5Platform::WantsUSB()
{
  return s_wants_usb;
}

void PS5Platform::MakePublic(const char* path, bool directory)
{
  (void)chmod(path, directory ? 0777 : 0666);
}

const std::string& PS5Platform::OutsideFolder()
{
  // /data/crux2 on the console's own storage first; then, for a whole Crux2 on a USB drive, a
  // folder crux2-data at the top of one (when the title could leave its sandbox for drives).
  static const std::string folder = []() -> std::string {
    std::vector<std::string> places = {DATA_DIR};
    if (IsElevated())
    {
      for (int i = 0; i < 8; i++)
        places.push_back("/mnt/usb" + std::to_string(i) + "/crux2-data");
    }
    for (const std::string& outside : places)
    {
      struct stat st;
      if (stat(outside.c_str(), &st) != 0 || !S_ISDIR(st.st_mode))
        continue;
      // It has to take a file: a folder that cannot be written to would lose every save.
      const std::string probe = outside + "/.crux2-write-test";
      const int fd = open(probe.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
      if (fd < 0)
      {
        ps5px_log("data folder: %s is there but cannot be written to (%s)", outside.c_str(), std::strerror(errno));
        continue;
      }
      close(fd);
      unlink(probe.c_str());
      MakePublic(outside.c_str(), true);
      ps5px_log("data folder: %s is there: Crux2's files are kept in it, outside the title folder", outside.c_str());
      return outside;
    }
    return std::string();
  }();
  return folder;
}

std::string PS5Platform::UserPath(const char* name)
{
  const std::string& outside = OutsideFolder();
  if (!outside.empty())
  {
    std::string there = Path::Combine(outside, name);
    if (Exists(there.c_str()))
      return there;
  }
  return Path::Combine(s_title_dir, name);
}

void PS5Platform::MountShares()
{
  // A virtual stream is stood in for by a real FILE on a file that is always there.
  static char shadow[192];
  std::snprintf(shadow, sizeof(shadow), "%s/sce_sys/param.json", s_title_dir);
  ps5vfs_set_shadow_path(shadow);
  ps5vfs_set_log(VFSLog);

  const std::string config = UserPath("network.cfg");
  if (!Exists(config.c_str()))
  {
    if (FILE* const fp = std::fopen(config.c_str(), "w"))
    {
      std::fputs(NETWORK_CFG_TEMPLATE, fp);
      std::fclose(fp);
      ps5px_log("network shares: wrote the template %s", config.c_str());
    }
    else
    {
      ps5px_log("network shares: cannot write %s: %s", config.c_str(), std::strerror(errno));
    }
  }
  MakePublic(config.c_str(), false);

  const int mounted = ps5vfs_load_network_config(config.c_str());
  if (mounted < 0)
    ps5px_log("network shares: %s cannot be read", config.c_str());
  else
    ps5px_log("network shares: %d in network.cfg", mounted);
}

std::vector<std::string> PS5Platform::FindGameFolders()
{
  std::vector<std::string> folders;

  // The title's own games folder.
  std::string games = Path::Combine(s_title_dir, "games");
  if (!FileSystem::DirectoryExists(games.c_str()))
    FileSystem::CreateDirectoryPath(games.c_str(), false);
  MakePublic(games.c_str(), true);
  folders.push_back(std::move(games));
  // And the one beside Crux2's files, when they are kept outside the title folder.
  if (!OutsideFolder().empty())
  {
    std::string outside = Path::Combine(OutsideFolder(), "games");
    if (FileSystem::DirectoryExists(outside.c_str()))
      folders.push_back(std::move(outside));
  }

  // Each network share.
  for (unsigned i = 0;; i++)
  {
    const char* const point = ps5vfs_mount_point(i);
    if (!point)
      break;
    if (std::strncmp(point, "/smb/", 5) == 0)
      folders.emplace_back(point);
  }

  // Drives (USB, M.2, the internal ext0): the folders with one of these names at the top of the drive
  // (not the whole drive, which may hold a great many disc images that are not PlayStation 2 games).
  if (s_elevated)
  {
    static constexpr const char* names[] = {"crux2", "pspcsx2", "pcsx2", "ps2", "ps2iso", "playstation2"};
    // (Whether the M.2 storage and ext0 are there and can be read, said once a start: a drive that
    // is mounted but refuses the title shows here with the reason.)
    // (What /mnt holds, once: where a drive the console has is mounted, when it is not where it is looked for.)
    if (DIR* const mnt = opendir("/mnt"))
    {
      std::string names;
      while (const dirent* const entry = readdir(mnt))
      {
        if (entry->d_name[0] != '.')
          names += std::string(names.empty() ? "" : " ") + entry->d_name;
      }
      closedir(mnt);
      ps5px_log("mounts: /mnt holds %s", names.empty() ? "nothing" : names.c_str());
    }
    for (const char* const ext : {"/mnt/ext0", "/mnt/ext1"})
    {
      struct stat st = {};
      if (stat(ext, &st) != 0)
        ps5px_log("%s %s: not there (%s)", std::strcmp(ext, "/mnt/ext1") == 0 ? "M.2 storage" : "internal storage", ext,
                  std::strerror(errno));
      else if (DIR* const dir = opendir(ext))
        closedir(dir);
      else
        ps5px_log("%s %s: there, but it cannot be read: %s (mode %o, owner %u)",
                  std::strcmp(ext, "/mnt/ext1") == 0 ? "M.2 storage" : "internal storage", ext, std::strerror(errno),
                  static_cast<unsigned>(st.st_mode & 07777), static_cast<unsigned>(st.st_uid));
    }
    for (const Drive& drive : Drives())
    {
      const std::string& root = drive.root;

      FileSystem::FindResultsArray entries;
      FileSystem::FindFiles(root.c_str(), "*", FILESYSTEM_FIND_FOLDERS | FILESYSTEM_FIND_RELATIVE_PATHS, &entries);
      unsigned found = 0;
      for (const FILESYSTEM_FIND_DATA& entry : entries)
      {
        for (const char* const name : names)
        {
          if (StringUtil::compareNoCase(entry.FileName, name))
          {
            folders.push_back(Path::Combine(root, entry.FileName));
            found++;
            break;
          }
        }
      }
      ps5px_log("%s %s: %u game folder%s (%zu folders at its top)", drive.label.c_str(), root.c_str(), found,
                (found == 1) ? "" : "s", entries.size());
    }
  }

  return folders;
}

std::vector<PS5Platform::Drive> PS5Platform::Drives()
{
  std::vector<Drive> drives;
  for (unsigned drive = 0; drive < 8; drive++)
  {
    std::string root = "/mnt/usb" + std::to_string(drive);
    if (FileSystem::DirectoryExists(root.c_str()))
      drives.push_back({std::move(root), "USB drive " + std::to_string(drive + 1)});
  }
  // The console's other storage, as OGBox lists it (ogbox_main.cpp): /mnt/ext0 is part of the internal
  // storage, /mnt/ext1 the M.2 SSD in the expansion slot (the owner, 2026-11-22).
  if (FileSystem::DirectoryExists("/mnt/ext0"))
    drives.push_back({"/mnt/ext0", "Internal storage (ext0)"});
  if (FileSystem::DirectoryExists("/mnt/ext1"))
    drives.push_back({"/mnt/ext1", "M.2 storage"});
  return drives;
}

namespace {
// Outside the sandbox the title runs as another user than inside it, and an FTP server as yet
// another: a memory card or a settings file written by one must be writable by the others.
// Everything the title keeps is opened up; what the build shipped and the user's games are left.
//
// v0.8.0 did this for every file before the first picture and again while closing, with a write
// to the disk for each: with covers for a whole library that was 8 s of black screen at the start
// and as long at the end (measured on a console, 2026-10-07). Now a file is looked at first and
// changed only when it has to be, the walk at the start is on a thread of its own, and the one
// at the end goes through the few folders a session writes to.
std::thread s_public_thread;
std::atomic_bool s_public_stop{false};

double SecondsSince(std::chrono::steady_clock::time_point then)
{
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - then).count();
}

void OpenUpEverything(bool session_only, const char* when)
{
  const auto started = std::chrono::steady_clock::now();
  PS5OpenUp::Opened count;
  PS5OpenUp::In(s_title_dir, session_only, &s_public_stop, &count);
  if (!PS5Platform::OutsideFolder().empty())
    PS5OpenUp::In(PS5Platform::OutsideFolder().c_str(), session_only, &s_public_stop, &count);
  ps5px_log("files: %u looked at, %u opened up for an FTP client%s (%.2f s, %s)%s", count.seen, count.changed,
            count.failed ? ", some could not be" : "", SecondsSince(started), when,
            s_public_stop.load(std::memory_order_relaxed) ? "; stopped before the end, the title is closing" : "");
}
} // namespace

void PS5Platform::MakeTitleFilesPublicInBackground()
{
  if (s_public_thread.joinable())
    return;
  s_public_stop.store(false, std::memory_order_relaxed);
  s_public_thread = std::thread([] { PS5Priority::SetCurrentThread(PS5Priority::Role::Background); OpenUpEverything(false, "in the background"); });
}

void PS5Platform::MakeSessionFilesPublic()
{
  // The walk of the start, should it still run: it stops at the next file.
  if (s_public_thread.joinable())
  {
    s_public_stop.store(true, std::memory_order_relaxed);
    s_public_thread.join();
  }
  s_public_stop.store(false, std::memory_order_relaxed);
  OpenUpEverything(true, "what this run wrote");
}

// The system service's status: a structure of 0x84 bytes (room is left for more), whose fifth byte
// is non-zero while the console's menu is over the title (PSSwanStation, by the same author,
// measured it on a console).
int PS5Platform::SystemMenuOver()
{
	alignas(8) unsigned char status[512] = {};
	const int result = sceSystemServiceGetStatus(status);
	static bool told = false;
	if (!told)
	{
		told = true;
		ps5px_log("system: the console's status answers %d (menu over the title: %d)", result, status[4]);
	}
	if (result != 0)
		return -1;
	return status[4] != 0 ? 1 : 0;
}

// A whole file written beside its place and then put there (FileSystem::RenamePath moves the old
// one aside first and checks the result: exFAT drives).
bool PS5Platform::WriteFileSafely(const char* path, const void* data, size_t size)
{
	const std::string part = std::string(path) + ".part";
	std::FILE* f = std::fopen(part.c_str(), "wb");
	if (f == nullptr)
		return false;
	const bool written = (size == 0 || std::fwrite(data, 1, size, f) == size);
	if (std::fclose(f) != 0 || !written)
	{
		unlink(part.c_str());
		return false;
	}
	if (!FileSystem::RenamePath(part.c_str(), path))
	{
		unlink(part.c_str());
		return false;
	}
	MakePublic(path, false);
	return true;
}
