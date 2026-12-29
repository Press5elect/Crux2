// Crux2 - DualShock 3 pads by Bluetooth: what the console gives (ps5_btpads.h).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The paired pads are in the settings' folder (bluetooth-pads.txt). A Realtek adapter's firmware is not in
// the package: it is fetched once from linux-firmware into the data folder's bluetooth/, and taken only
// with the SHA-256 that is expected.

#include "ps5_btpads.h"
#include "ps5_fixes_fetch.h"
#include "ps5_platform.h"
#include "ps5_priority.h"
#include "ps5_ui.h"

#include "Config.h"

#include "common/FileSystem.h"
#include "common/HTTPDownloader.h"
#include "common/Path.h"

#include "fmt/format.h"

#include <chrono>
#include <mutex>
#include <thread>

namespace PS5BtPads
{
	namespace
	{
		using ps5::bluetooth::realtek::Chip;
		using ps5::bluetooth::realtek::File;
		using Clock = std::chrono::steady_clock;

		// (The thread that fetches is not waited for at the end: everything it uses stays.)
		struct Fetcher
		{
			std::mutex mutex;
			bool fetching = false, failed = false;
			Clock::time_point next{};
		};
		Fetcher& TheFetcher()
		{
			static Fetcher* fetcher = new Fetcher;
			return *fetcher;
		}

		bool IsIt(const File& file, const std::vector<uint8_t>& bytes)
		{
			return bytes.size() == file.size && PS5Fixes::Sha256Hex(bytes.data(), bytes.size()) == file.sha256;
		}

		bool Read(const std::string& folder, const File& file, std::vector<uint8_t>& bytes)
		{
			std::optional<std::vector<u8>> kept = FileSystem::ReadBinaryFile(Path::Combine(folder, file.name).c_str());
			if (!kept || !IsIt(file, *kept))
				return false;
			bytes = std::move(*kept);
			return true;
		}

		bool Fetch(HTTPDownloader& http, const std::string& folder, const File& file, bool again)
		{
			std::vector<uint8_t> bytes;
			if (Read(folder, file, bytes))
				return true;
			// A copy of linux-firmware, then itself (which gave the console a page in the file's place, 2026-12-29):
			// the same bytes, or they are not taken.
			const std::string places[] = {
				fmt::format("https://raw.githubusercontent.com/endlessm/linux-firmware/master/rtl_bt/{}", file.name),
				fmt::format("https://git.kernel.org/pub/scm/linux/kernel/git/firmware/linux-firmware.git/plain/rtl_bt/{}?id={}", file.name,
					file.commit),
			};
			for (const std::string& place : places)
			{
				s32 result = HTTPDownloader::HTTP_STATUS_ERROR;
				bytes.clear();
				http.CreateRequest(place, [&](s32 status, const std::string&, HTTPDownloader::Request::Data data) {
					result = status;
					bytes = std::move(data);
				});
				http.WaitForAllRequests();
				if (result != HTTPDownloader::HTTP_STATUS_OK || !IsIt(file, bytes))
				{
					if (!again) // (it is tried every half minute)
						ps5px_log("bluetooth pads: %s: %s (%d)", place.c_str(),
							result == HTTPDownloader::HTTP_STATUS_OK ? "not the file that is expected" : "did not come", static_cast<int>(result));
					continue;
				}
				FileSystem::CreateDirectoryPath(folder.c_str(), true);
				PS5Platform::MakePublic(folder.c_str(), true);
				const std::string path = Path::Combine(folder, file.name);
				const bool kept = FileSystem::WriteBinaryFile(path.c_str(), bytes.data(), bytes.size());
				if (kept)
					PS5Platform::MakePublic(path.c_str(), false);
				ps5px_log("bluetooth pads: %s fetched (%zu bytes): %s", file.name, bytes.size(), kept ? "kept" : "could NOT be saved");
				return kept;
			}
			return false;
		}

		FirmwareAnswer Firmware(const Chip& chip, std::vector<uint8_t>& firmware, std::vector<uint8_t>& configuration)
		{
			Fetcher& f = TheFetcher();
			const std::string folder = Path::Combine(EmuFolders::DataRoot, "bluetooth");
			std::scoped_lock lock(f.mutex);
			if (f.fetching)
				return f.failed ? FirmwareAnswer::Missing : FirmwareAnswer::Coming;
			if (Clock::now() < f.next)
				return FirmwareAnswer::Missing;
			if (Read(folder, chip.firmware, firmware) && Read(folder, chip.configuration, configuration))
			{
				f.failed = false;
				return FirmwareAnswer::Here;
			}
			f.fetching = true;
			std::thread([&chip, folder, again = f.failed] { // (the chips are a table that stays)
				PS5Priority::SetCurrentThread(PS5Priority::Role::Background);
				bool all = false;
				if (const std::unique_ptr<HTTPDownloader> http = HTTPDownloader::Create())
				{
					http->SetTimeout(30.0f);
					all = Fetch(*http, folder, chip.firmware, again) && Fetch(*http, folder, chip.configuration, again);
				}
				Fetcher& done = TheFetcher();
				std::scoped_lock lock(done.mutex);
				done.failed = !all;
				done.next = all ? Clock::time_point{} : Clock::now() + std::chrono::seconds(30);
				done.fetching = false;
			}).detach();
			return f.failed ? FirmwareAnswer::Missing : FirmwareAnswer::Coming;
		}
	} // namespace

	Services ConsoleServices()
	{
		ps5::usb::SetHooks([](const char* line) { ps5px_log("%s", line); }, nullptr);
		Services s;
		s.bus = ps5::usb::SystemBus();
		const std::string path = Path::Combine(EmuFolders::Settings, "bluetooth-pads.txt");
		s.load = [path] { return FileSystem::ReadFileToString(path.c_str()).value_or(std::string()); };
		s.save = [path](const std::string& text) {
			if (!FileSystem::WriteStringToFile(path.c_str(), text))
				return false;
			PS5Platform::MakePublic(path.c_str(), false);
			return true;
		};
		s.firmware = Firmware;
		s.tell = [](const std::string& text) { PS5UI::Toast(text); };
		return s;
	}
} // namespace PS5BtPads
