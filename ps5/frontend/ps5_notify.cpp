// Crux2 - RetroAchievements' unlocks announced by the console itself (ps5_notify.h).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// A thread of its own sends the notices one after another. Three ways, in this order: the console's
// sceNotificationSend in this process; the same call made by a small payload
// (ps5/elevation/notify-relay) that the payload loader runs; and the console's plain text message,
// after which PCSX2 draws its own notices until the title is started again.

#include "ps5_notify.h"

#include "../broker/posix.hpp"

#ifndef CRUX2_NOTIFY_TEST
#include "Host.h"
#include "ps5_keyboard.h"
#endif

#include <algorithm>
#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <mutex>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <utility>
#include <vector>

extern "C" {
void ps5px_log(const char* format, ...) __attribute__((format(printf, 1, 2)));
void ps5px_notify(const char* message);
const char* ps5px_title_dir(void);
}

namespace PS5Notify
{
namespace
{
using Clock = std::chrono::steady_clock;

constexpr size_t kBacklog = 16;       // notices waiting; more are refused
constexpr int kGapMs = 6500;          // between two notices: the console shows one at a time
constexpr int kAfterLoadMs = 8000;    // after a game's achievements were loaded
constexpr int kLoaderPort = 9021;
constexpr int kConnectMs = 500;
constexpr int kSendMs = 5000;
constexpr int kCloseMs = 5000;

// The relay's slot, as notify_relay.c has it: the magic, then this, then the text.
constexpr char kSlotMagic[24] = "Crux2 notice slot, 16 K";
struct SlotSizes
{
	uint32_t capacity, length;
};

struct State
{
	std::mutex mutex;
	std::condition_variable changed;
	std::deque<std::pair<Notice, int64_t>> backlog; // and when each was made
	Clock::time_point not_before{};
	bool started = false; // the thread
	bool sending = false;
	bool refused = false; // the console could not show one: until the title is started again
};

// Never destroyed: the thread uses it until the process ends.
State& Shared()
{
	static State* const state = new State;
	return *state;
}

// A value the test sets in the environment; in the title always `usual`.
std::string TestValue([[maybe_unused]] const char* name, std::string usual)
{
#ifdef CRUX2_NOTIFY_TEST
	if (const char* const value = std::getenv(name))
		return value;
#endif
	return usual;
}

std::chrono::milliseconds Pause(int ms)
{
	return std::chrono::milliseconds(std::atoi(TestValue("CRUX2_NOTIFY_GAP_MS", std::to_string(ms)).c_str()));
}

std::string Quoted(const std::string& text)
{
	std::string out = "\"";
	for (const char c : text)
	{
		char code[8] = {c};
		if (c == '"' || c == '\\')
			out += '\\';
		else if (static_cast<unsigned char>(c) < 0x20)
			std::snprintf(code, sizeof(code), "\\u%04x", static_cast<unsigned>(c));
		out += code;
	}
	return out + '"';
}

// ------------------------------------------------------------------------ (a) from this process

#ifndef CRUX2_NOTIFY_TEST
using SendFn = int (*)(int user, bool logged, const char* json);

SendFn LoadSend()
{
	using LoadFn = int (*)(const char*, size_t, const void*, uint32_t, void*, int*);
	const auto load = reinterpret_cast<LoadFn>(PS5SystemModules::FindFunction("libkernel", "sceKernelLoadStartModule", "wzvqT4UqKX8"));
	if (!load)
	{
		ps5px_log("notify: the module loader was not found");
		return nullptr;
	}
	int handle = -1;
	for (const char* folder : {"/system/common/lib/", "/system/priv/lib/", "/system_ex/common_ex/lib/", "/system_ex/priv_ex/lib/"})
	{
		const std::string path = std::string(folder) + "libSceNotification.sprx";
		int result = 0;
		handle = load(path.c_str(), 0, nullptr, 0, nullptr, &result);
		if (handle < 0)
			continue;
		const auto send = reinterpret_cast<SendFn>(PS5SystemModules::FindInHandle(handle, "sceNotificationSend", "jSWBvOPfSOk"));
		ps5px_log("notify: %s loaded, sceNotificationSend %s", path.c_str(), send ? "found" : "not found");
		return send;
	}
	ps5px_log("notify: the title can't load libSceNotification (%#x)", static_cast<unsigned>(handle));
	return nullptr;
}

bool SendFromTitle(const std::string& json)
{
	static const SendFn send = LoadSend();
	if (!send)
		return false;
	// Kept until the next one: the library posts from a thread of its own.
	static std::string kept;
	kept = json;
	const int result = send(0xFE, true, kept.c_str());
	static bool said[2] = {};
	if (!std::exchange(said[result == 0], true))
		ps5px_log("notify: sceNotificationSend in the title: %#x", static_cast<unsigned>(result));
	return result == 0;
}
#else
bool SendFromTitle(const std::string&) { return false; }
#endif

// ------------------------------------------------------------------------------- (b) the relay

// 0, or the errno.
int Connect(int fd, int port)
{
	// (FIONBIO: fcntl's O_NONBLOCK does not take on the console's sockets)
	int on = 1;
	if (ioctl(fd, FIONBIO, &on) != 0)
		return errno;
	sockaddr_in to{};
	to.sin_family = AF_INET;
	to.sin_port = htons(static_cast<uint16_t>(port));
	to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof(to)) == 0)
		return 0;
	if (errno != EINPROGRESS && errno != EWOULDBLOCK && errno != EINTR)
		return errno;
	pollfd p{fd, POLLOUT, 0};
	const int ready = poll(&p, 1, kConnectMs);
	if (ready <= 0)
		return ready == 0 ? ETIMEDOUT : errno;
	int error = 0;
	socklen_t size = sizeof(error);
	return getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 ? error : errno;
}

bool SendByRelay(const std::string& json)
{
	const std::string path = TestValue("CRUX2_NOTIFY_RELAY", std::string(ps5px_title_dir()) + "/notify-relay.elf");
	std::string program;
	std::vector<char> part(65536);
	if (std::FILE* const file = std::fopen(path.c_str(), "rb"))
	{
		while (const size_t got = std::fread(part.data(), 1, part.size(), file))
			program.append(part.data(), got);
		if (std::ferror(file))
			program.clear();
		std::fclose(file);
	}
	program = FillRelay(std::move(program), json);
	if (program.empty())
	{
		ps5px_log("notify: %s can't be read, or can't take the notice (%zu bytes)", path.c_str(), json.size());
		return false;
	}
	const int fd = socket(AF_INET, SOCK_STREAM, 0);
	const int port = std::atoi(TestValue("CRUX2_NOTIFY_PORT", std::to_string(kLoaderPort)).c_str());
	if (const int error = fd < 0 ? errno : Connect(fd, port))
	{
		ps5px_log("notify: no payload loader at 127.0.0.1:%d (errno %d: %s)", port, error, std::strerror(error));
		if (fd >= 0)
			close(fd);
		return false;
	}
	if (!::broker::send_all(fd, program.data(), program.size(), kSendMs))
	{
		ps5px_log("notify: sending the relay to the payload loader broke off (errno %d)", errno);
		close(fd);
		return false;
	}
	shutdown(fd, SHUT_WR);
	// What the loader says is let go; it closes the connection when it is done.
	::broker::recv_exact(fd, part.data(), part.size(), kCloseMs);
	close(fd);
	static bool said = false;
	if (!std::exchange(said, true))
		ps5px_log("notify: sent by the relay (%zu bytes) through the payload loader", program.size());
	return true;
}

// ------------------------------------------------------------------------------------ the thread

// False: only as plain text.
bool Deliver(const Notice& n, int64_t unix_ms, bool refused)
{
	if (!refused)
	{
		const std::string json = NoticeJson(n, unix_ms);
		if (SendFromTitle(json) || SendByRelay(json))
			return true;
		ps5px_log("notify: the console can't show these: a plain message now, PCSX2's own from here on");
	}
	ps5px_notify((n.text.empty() ? n.title : n.title + "\n" + n.text).c_str());
	return false;
}

void* ThreadMain(void*)
{
	State& state = Shared();
	std::unique_lock<std::mutex> lock(state.mutex);
	for (;;)
	{
		state.changed.wait(lock, [&] { return !state.backlog.empty(); });
		// (a copy: a game loaded meanwhile moves it, and the wait begins again)
		const Clock::time_point when = state.not_before;
		if (Clock::now() < when)
		{
			state.changed.wait_until(lock, when);
			continue;
		}
		const auto next = std::move(state.backlog.front());
		state.backlog.pop_front();
		state.sending = true;
		const bool refused = state.refused;
		state.not_before = std::max(state.not_before, Clock::now() + Pause(kGapMs));
		lock.unlock();
		const bool shown = Deliver(next.first, next.second, refused);
		lock.lock();
		state.refused = !shown;
		state.sending = false;
		state.changed.notify_all();
	}
}

bool StartThread()
{
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	pthread_attr_setstacksize(&attr, 1u << 20);
	pthread_t thread;
	const int error = pthread_create(&thread, &attr, &ThreadMain, nullptr);
	pthread_attr_destroy(&attr);
	if (error != 0)
		ps5px_log("notify: no thread (%d)", error);
	return error == 0;
}

bool Ask(Notice notice)
{
	if (!ConsoleNotificationsOn())
		return false;
	const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	State& state = Shared();
	std::lock_guard<std::mutex> lock(state.mutex);
	if (state.refused || state.backlog.size() >= kBacklog)
		return false;
	if (!state.started && !(state.started = StartThread()))
		return false;
	state.backlog.push_back({std::move(notice), now});
	state.changed.notify_all();
	return true;
}
} // namespace

std::string NoticeJson(const Notice& notice, int64_t unix_ms)
{
	// The number goes on from the time, so that a later run does not use an earlier one's again.
	static std::atomic<int64_t> s_made{0};
	const int64_t id = 1 + (unix_ms / 100 + s_made++) % 2000000000;

	const std::time_t seconds = static_cast<std::time_t>(unix_ms / 1000);
	std::tm utc{};
	gmtime_r(&seconds, &utc);
	char date[32];
	const size_t length = std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", &utc);
	std::snprintf(date + length, sizeof(date) - length, ".%03dZ", static_cast<int>(unix_ms % 1000));

	std::string view;
	if (notice.picture.starts_with("https://") || notice.picture.starts_with("/data/"))
		view += R"("icon":{"type":"Url","parameters":{"url":)" + Quoted(notice.picture) + "}},";
	view += R"("message":{"body":)" + Quoted(notice.title) + "}";
	if (!notice.text.empty())
		view += R"(,"subMessage":{"body":)" + Quoted(notice.text) + "}";

	return std::string(R"({"rawData":{"viewTemplateType":"InteractiveToastTemplateB","channelType":"Trophies","useCaseId":"IDC",)") +
		   R"("soundEffect":")" + (notice.platinum ? "psfx_platinum_trophy_toast" : "psfx_trophy_toast") +
		   R"(","toastOverwriteType":"No","isImmediate":true,"priority":100,"viewData":{)" + view +
		   R"(}},"createdDateTime":")" + date + R"(","localNotificationId":")" + std::to_string(id) + R"("})";
}

std::string FillRelay(std::string program, const std::string& json)
{
	const std::string magic(kSlotMagic, sizeof(kSlotMagic));
	const size_t at = program.find(magic);
	if (at == std::string::npos || program.find(magic, at + 1) != std::string::npos)
		return {};
	const size_t sizes_at = at + magic.size(), text_at = sizes_at + sizeof(SlotSizes);
	if (text_at > program.size())
		return {};
	SlotSizes sizes;
	std::memcpy(&sizes, program.data() + sizes_at, sizeof(sizes));
	// (the text's end is a zero byte, which the empty slot has already)
	if (sizes.length != 0 || sizes.capacity > program.size() - text_at || json.empty() || json.size() >= sizes.capacity)
		return {};
	sizes.length = static_cast<uint32_t>(json.size());
	std::memcpy(program.data() + sizes_at, &sizes, sizeof(sizes));
	std::memcpy(program.data() + text_at, json.data(), json.size());
	return program;
}

bool ConsoleNotificationsOn()
{
#ifdef CRUX2_NOTIFY_TEST
	return std::getenv("CRUX2_NOTIFY_OFF") == nullptr;
#else
	return Host::GetBaseBoolSettingValue("Achievements", "ConsoleNotifications", true);
#endif
}

bool AchievementUnlocked(const std::string& title, const std::string& description, const std::string& picture)
{
	return Ask({title, description, picture, false});
}

bool AchievementsMastered(const std::string& title, const std::string& text, const std::string& picture)
{
	return Ask({title, text, picture, true});
}

void AchievementsGameLoaded()
{
	State& state = Shared();
	std::lock_guard<std::mutex> lock(state.mutex);
	state.not_before = std::max(state.not_before, Clock::now() + Pause(kAfterLoadMs));
}

bool WaitUntilSent(int wait_ms)
{
	State& state = Shared();
	std::unique_lock<std::mutex> lock(state.mutex);
	return state.changed.wait_for(lock, std::chrono::milliseconds(wait_ms), [&] { return state.backlog.empty() && !state.sending; });
}
} // namespace PS5Notify
