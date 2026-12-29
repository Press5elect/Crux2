// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Press5elect
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Cemu-PS5 by Press5elect"; see NOTICE.
//
// Crux2, from Cemu-PS5 (by Press5elect) - what every USB bus shares: the descriptors read, the log. See usb_bus.h.
#include "usb_bus.h"

#include <atomic>
#include <cerrno>
#include <cstdarg>
#include <cstdio>

namespace ps5::usb
{
	namespace
	{
		std::atomic<void (*)(const char*)> s_log{nullptr};
		std::atomic<void (*)(const char*)> s_thread{nullptr};
	}

	std::vector<Interface> Interfaces(const std::vector<uint8_t>& configuration)
	{
		constexpr uint8_t kInterface = 4, kEndpoint = 5;
		std::vector<Interface> found;
		bool first = false; // the setting that is in use until another one is chosen
		for (size_t at = 0; at + 2 <= configuration.size();)
		{
			const uint8_t* d = &configuration[at];
			const size_t length = d[0];
			if (length < 2 || at + length > configuration.size())
				break;
			if (d[1] == kInterface && length >= 9)
			{
				first = d[3] == 0;
				if (first)
					found.push_back({d[2], d[5], d[6], d[7], {}});
			}
			else if (d[1] == kEndpoint && length >= 7 && first)
				found.back().endpoints.push_back({d[2], static_cast<uint8_t>(d[3] & 3), static_cast<uint16_t>((d[4] | d[5] << 8) & 0x7FF)});
			at += length;
		}
		return found;
	}

	bool MeansGone(int error)
	{
		// ENOTTY: what the console answers for the open node of a device that was unplugged.
		return error == ENXIO || error == ENODEV || error == EBADF || error == ENOTTY;
	}

	void SetHooks(void (*log)(const char* line), void (*thread)(const char* name))
	{
		s_log = log;
		s_thread = thread;
	}

	void Log(const char* format, ...)
	{
		const auto log = s_log.load();
		if (!log)
			return;
		char line[400];
		va_list args;
		va_start(args, format);
		std::vsnprintf(line, sizeof(line), format, args);
		va_end(args);
		log(line);
	}

	void NameThread(const char* name)
	{
		if (const auto thread = s_thread.load())
			thread(name);
	}

#if !defined(__PROSPERO__)
	Bus* SystemBus() { return nullptr; }
#endif
}
