// Crux2 - the GPU tuner's runtime (ps5_gpu_tuner.h).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.

#include "ps5_gpu_tuner.h"
#include "ps5_gpu_tuner_core.h"

#include "Config.h"
#include "GS/GS.h"
#include "GS/GSPerfMon.h"
#include "GS/Renderers/Common/GSDevice.h"
#include "Host.h"
#include "IconsFontAwesome.h"
#include "PerformanceMetrics.h"
#include "VMManager.h"

#include "common/FileSystem.h"
#include "common/Path.h"

#include "fmt/format.h"

#include <algorithm>
#include <cstdio>
#include <optional>

extern "C" void ps5px_log(const char* format, ...);
// The driver's (ps5/patches/mesa-27/0025); not there in an older archive.
extern "C" void radv_set_live_tuning(uint32_t bits) __attribute__((weak));

namespace PS5GpuTuner
{
	namespace
	{
		// Changed when a way changes what it does: every game is measured again.
		constexpr const char* FILE_HEADER = "crux2 gpu tuner 2";
		constexpr float BUSY = 60.0f;        // percent: under it there is nothing to win
		constexpr double ORDERED_DRAWS = 50; // a frame: under it the ordered view's ways say nothing
		constexpr int BUSY_FRAMES = 300;     // before it starts: the game's loading and menus are past

		PS5GpuTunerCore s_core;
		std::string s_serial;
		uint32_t s_can = 0;    // what this driver and device offer
		uint32_t s_known = 0;  // decided for this game
		uint32_t s_use = 0;    // of those, kept
		int s_busy = 0;
		bool s_on = false;

		const char* Name(uint32_t way)
		{
			switch (way)
			{
				case OrderedUnbinned: return "ordered view draws without binning";
				case LateLock: return "textures read before the ordered view's lock";
				case OrderedWave32: return "ordered view shaders in waves of 32";
				default: return "?";
			}
		}

		std::string FilePath() { return Path::Combine(EmuFolders::Cache, "gpu-tuner.txt"); }

		// What was measured and kept, or is being tried; with it, while the setting is on, what every game uses.
		void Use(uint32_t ways)
		{
			ways |= s_on ? ALWAYS : 0u;
			s_ways.store(ways, std::memory_order_relaxed);
			if (radv_set_live_tuning)
				radv_set_live_tuning(ways & DRIVER_WAYS);
		}

		// The file: its header, then a line a game: serial, ways decided, ways kept, the way being tried. That
		// one is written before it is used and taken out when it is decided or the game closed: found there at a
		// game's start, the title did not live through it (a hang, perhaps), and it is not tried again.
		void Load()
		{
			const std::optional<std::string> text = FileSystem::ReadFileToString(FilePath().c_str());
			if (!text.has_value() || !text->starts_with(FILE_HEADER))
				return;
			size_t at = 0;
			while (at < text->size())
			{
				const size_t end = std::min(text->find('\n', at), text->size());
				char serial[64];
				unsigned known, use, trying = 0;
				if (std::sscanf(text->substr(at, end - at).c_str(), "%63s %x %x %x", serial, &known, &use, &trying) >= 3 && s_serial == serial)
				{
					s_known = known | trying;
					s_use = use & known & ~trying;
					if (trying != 0)
						ps5px_log("gpu tuner: %s: the title ended while it tried %s: not used", serial, Name(trying));
				}
				at = end + 1;
			}
		}

		void Save()
		{
			std::string out = std::string(FILE_HEADER) + "\n";
			if (const std::optional<std::string> text = FileSystem::ReadFileToString(FilePath().c_str());
				text.has_value() && text->starts_with(FILE_HEADER))
			{
				size_t at = out.size();
				while (at < text->size())
				{
					const size_t end = std::min(text->find('\n', at), text->size());
					const std::string line = text->substr(at, end - at);
					if (!line.empty() && !line.starts_with(s_serial + " "))
						out += line + "\n";
					at = end + 1;
				}
			}
			out += fmt::format("{} {:x} {:x} {:x}\n", s_serial, s_known, s_use, s_core.Trying());
			if (!FileSystem::WriteStringToFile(FilePath().c_str(), out))
				ps5px_log("gpu tuner: %s could not be written", FilePath().c_str());
		}

		/// Where the GPU's time went while it was measured, by the kind of work.
		void LogGpuTime()
		{
			if (!g_gs_device)
				return;
			if (const std::string line = g_gs_device->PS5TakeGpuWindow(); !line.empty())
				ps5px_log("gpu tuner: while measuring: %s", line.c_str());
		}

		void NoteTrying()
		{
			ps5px_log("gpu tuner: %s: trying %s", s_serial.c_str(), Name(s_core.Trying()));
			Save();
		}
	} // namespace

	void GameChanged(const std::string& serial, bool wave32)
	{
		// (The game before was closed in the middle of it: what was being tried is tried again next time.)
		const bool unfinished = s_on && s_core.Running();
		s_core = {};
		if (unfinished)
		{
			Save();
			LogGpuTime();
		}
		s_serial = serial;
		s_known = s_use = 0;
		s_busy = 0;
		s_on = !serial.empty() && Host::GetBoolSettingValue("EmuCore/GS", "PS5GpuTuner", true);
		s_can = (radv_set_live_tuning ? DRIVER_WAYS : 0u) | (wave32 ? OrderedWave32 : 0u);
		if (s_on)
		{
			Load();
			s_known &= s_can;
			s_use &= s_can;
			ps5px_log("gpu tuner: %s: %s: used in every game", serial.c_str(), Name(ALWAYS));
			if ((s_can & ~s_known) != 0)
				ps5px_log("gpu tuner: %s is measured once its ordered view draws keep the graphics chip busy", serial.c_str());
			for (uint32_t way = 1; way <= OrderedWave32; way <<= 1)
			{
				if (s_known & way)
					ps5px_log("gpu tuner: %s: %s: %s (measured before)", serial.c_str(), Name(way), (s_use & way) ? "used" : "not used");
			}
		}
		Use(s_use);
	}

	void Frame(float gpu_ms, bool making_pipelines)
	{
		if (!s_on)
			return;
		const bool steady = VMManager::GetState() == VMState::Running && GSIsHardwareRenderer() &&
		                    VMManager::GetLimiterMode() == LimiterModeType::Nominal;
		if (!s_core.Running())
		{
			const uint32_t left = s_can & ~s_known;
			if (left == 0 || !steady)
				return;
			const bool busy = PerformanceMetrics::GetGPUUsage() >= BUSY && g_perfmon.Get(GSPerfMon::DrawCallsROV) >= ORDERED_DRAWS;
			s_busy = busy ? s_busy + 1 : 0;
			if (s_busy < BUSY_FRAMES)
				return;
			s_busy = 0;
			// What is known already stays in use under what is measured.
			s_core.Start(left, SHADER_WAYS);
			ps5px_log("gpu tuner: %s: measuring starts (GPU %.0f%%, %.1f ms a frame, %.0f ordered view draws)", s_serial.c_str(),
				PerformanceMetrics::GetGPUUsage(), PerformanceMetrics::GetGPUAverageTime(), g_perfmon.Get(GSPerfMon::DrawCallsROV));
			// (The GPU time by kind of work so far is of the menus and the loading too: the sums start again here.)
			g_gs_device->PS5TakeGpuWindow();
			NoteTrying();
			Use(s_use | s_core.Ways());
			return;
		}

		// (A scene that no longer loads the chip, a menu say, waits as a pause does.)
		const bool decided = s_core.Frame(gpu_ms, steady && !making_pipelines && PerformanceMetrics::GetGPUUsage() >= BUSY * 0.5f);
		if (decided)
		{
			const PS5GpuTunerCore::Result& r = s_core.Last();
			s_known |= r.bit;
			if (r.kept)
				s_use |= r.bit;
			ps5px_log("gpu tuner: %s: %s: %.2f ms a frame with, %.2f without (%+.1f%%, faster in %u of %u): %s", s_serial.c_str(),
				Name(r.bit), r.with_ms, r.without_ms, -r.gain * 100.0f, r.faster, PS5GpuTunerCore::PAIRS, r.kept ? "kept" : "not kept");
			if (s_core.Running())
			{
				NoteTrying();
			}
			else
			{
				Save();
				LogGpuTime();
				ps5px_log("gpu tuner: %s: measured", s_serial.c_str());
				// (On for every game: a word only where there is something to say.)
				if (s_core.Kept() != 0)
				{
					Host::AddIconOSDMessage("PS5GpuTuner", ICON_FA_GAUGE_HIGH, std::string("GPU tuning: this game is lighter on the GPU now"),
						Host::OSD_QUICK_DURATION);
				}
			}
		}
		Use(s_use | s_core.Ways());
	}
} // namespace PS5GpuTuner
