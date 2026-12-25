// Crux2 - the GPU tuner: finds out while a game runs which ways of working its picture off take the graphics
// chip less time, and keeps those ([EmuCore/GS] PS5GpuTuner, on by default).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// None of the ways changes a pixel. One is used from the start: textures read before the ordered view's lock
// (measured on the console in SLUS-21376 at 6x: 16.7 ms of GPU time a frame without, 11.1 with). Which others are
// faster depends on the game, and a PC cannot tell: so the console measures. The first time a game with
// ordered view draws keeps the graphics chip busy, each is tried in turns of a third of a second for about 15 s
// (ps5_gpu_tuner_core.h); what helped is kept in <cache>/gpu-tuner.txt by the game's serial and used from its
// next start on.

#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace PS5GpuTuner
{
	enum Way : uint32_t
	{
		// The driver's (radv_set_live_tuning, ps5/patches/mesa-27/0025). Its bit 0, pixel shaders on all 36 compute
		// units, was measured too and gained nothing (17.67 ms against 17.68): not tried any more.
		OrderedUnbinned = 1u << 1, // ordered view draws rasterized as they come, not bin by bin
		// The ordered view's shaders (GSDeviceVK).
		LateLock = 1u << 2,        // textures read before a pixel waits for the ones under it (ROV_LATE_LOCK)
		OrderedWave32 = 1u << 3,   // 32 pixels a wave, not 64: fewer wait together
	};
	inline constexpr uint32_t DRIVER_WAYS = OrderedUnbinned;
	inline constexpr uint32_t SHADER_WAYS = LateLock | OrderedWave32;
	/// Used in every game while the setting is on, and not measured.
	inline constexpr uint32_t ALWAYS = LateLock;

	/// The ways in use now (read where draws pick their pipeline).
	inline std::atomic<uint32_t> s_ways{0};
	inline uint32_t Ways() { return s_ways.load(std::memory_order_relaxed); }

	/// GS thread: a game starts (or ends: an empty serial), before its pipelines are made ahead. `wave32`:
	/// whether the device takes a wave size for fragment shaders.
	void GameChanged(const std::string& serial, bool wave32);

	/// GS thread, once a picture shown: the GPU's time read since the last one, and whether pipelines are
	/// still being made.
	void Frame(float gpu_ms, bool making_pipelines);
} // namespace PS5GpuTuner
