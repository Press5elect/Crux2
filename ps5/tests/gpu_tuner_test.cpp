// Crux2 - the GPU tuner's measuring (ps5/frontend/ps5_gpu_tuner_core.h) against made-up graphics chips.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.

#include "ps5_gpu_tuner_core.h"

#include <cstdio>
#include <deque>
#include <random>

static int s_failed = 0;
static void Check(bool ok, const char* what)
{
	std::printf("%s: %s\n", ok ? "ok" : "FAILED", what);
	s_failed += ok ? 0 : 1;
}

struct Chip
{
	double gain[4] = {};      // what each way saves (0.05: 5% less)
	double noise = 0.03;      // each frame's
	double drift = 0;         // the scene growing heavier, a second
	bool half_rate = false;   // a 30 fps game: every other frame has no work
	double jump_chance = 0;   // a new scene, 0.6 to 1.6 times as heavy, chance a frame
	double unsteady_chance = 0;
};

// The time read at a frame is of the frame three before it, as on the console.
static uint32_t Run(const Chip& chip, uint32_t ways, uint32_t with_shaders, unsigned seed, uint32_t* frames_out = nullptr)
{
	std::mt19937 rng(seed);
	std::normal_distribution<double> normal(0.0, 1.0);
	std::uniform_real_distribution<double> uniform(0.0, 1.0);
	PS5GpuTunerCore core;
	core.Start(ways, with_shaders);
	std::deque<double> late(3, 16.0);
	double scene = 16.0;
	uint32_t frame = 0;
	for (; core.Running() && frame < 100000; frame++)
	{
		double ms = scene;
		for (int i = 0; i < 4; i++)
			ms *= (core.Ways() & (1u << i)) ? 1.0 - chip.gain[i] : 1.0;
		ms *= 1.0 + chip.noise * normal(rng);
		if (chip.half_rate)
			ms = (frame & 1) ? 0.0 : ms * 2.0;
		scene *= 1.0 + chip.drift / 60.0;
		if (uniform(rng) < chip.jump_chance)
			scene = 16.0 * (0.6 + uniform(rng));
		late.push_back(ms);
		core.Frame(static_cast<float>(late.front()), uniform(rng) >= chip.unsteady_chance);
		late.pop_front();
	}
	if (frames_out)
		*frames_out = frame;
	return core.Running() ? ~0u : core.Kept();
}

// How many of 200 runs end with `expected`.
static int Right(const Chip& chip, uint32_t expected)
{
	int right = 0;
	for (unsigned seed = 0; seed < 200; seed++)
		right += Run(chip, 15, 12, seed) == expected;
	return right;
}

int main()
{
	uint32_t frames = 0;
	Chip chip;
	chip.gain[0] = 0.05, chip.gain[1] = -0.05, chip.gain[3] = 0.10;
	Check(Run(chip, 15, 12, 1, &frames) == 9, "the ways that help are kept, the one that harms and the one that does nothing are not");
	std::printf("    %u frames, %.0f s at 60 a second\n", frames, frames / 60.0);
	Check(frames < 75 * 60, "four ways are measured in 75 s");
	Check(Right(chip, 9) == 200, "in every one of 200 runs with 3% noise");
	chip.drift = 0.02;
	Check(Right(chip, 9) == 200, "a scene growing 2% heavier a second");
	chip.drift = -0.02;
	Check(Right(chip, 9) == 200, "a scene growing 2% lighter a second");
	chip.drift = 0;
	chip.jump_chance = 1.0 / 300;
	Check(Right(chip, 9) >= 196, "a scene of another weight every 5 s (98% of the runs)");
	chip.jump_chance = 0;
	chip.half_rate = true;
	Check(Right(chip, 9) == 200, "a game of 30 frames a second");
	chip.half_rate = false;
	chip.unsteady_chance = 1.0 / 120;
	Check(Right(chip, 9) == 200, "frames that say nothing now and then");
	const Chip nothing{.noise = 0.05};
	Check(Right(nothing, 0) == 200, "nothing is kept where nothing helps, with 5% noise");
	Check(Run(chip, 0, 0, 1) == 0, "no way to try: done at once");
	Check(Run(chip, 8, 8, 1) == 8, "one way alone");

	// Nothing drawn, then a frame that never is steady: it does not decide, and does not end.
	PS5GpuTunerCore core;
	core.Start(1, 0);
	for (int i = 0; i < 10000; i++)
		core.Frame(0.0f, true);
	Check(core.Running(), "a screen with nothing drawn decides nothing");
	core.Start(1, 0);
	for (int i = 0; i < 10000; i++)
		core.Frame(16.0f, false);
	Check(core.Running() && core.Ways() == 0, "a paused game decides nothing and stays as it was");

	std::printf(s_failed ? "GPU tuner test FAILED\n" : "GPU tuner test passed\n");
	return s_failed != 0;
}
