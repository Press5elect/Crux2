// Crux2 - the console's notices (frontend/ps5_notify.cpp): the JSON, the relay's slot, and the
// sending to a stand-in payload loader on this machine.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
//   notify_test <work folder>

#include "ps5_notify.h"

#include <arpa/inet.h>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

static int s_failures = 0;
#define CHECK(condition) \
	do \
	{ \
		if (!(condition)) \
		{ \
			s_failures++; \
			std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); \
		} \
	} while (0)

static std::mutex s_mutex;
static std::vector<std::string> s_plain; // what ps5px_notify was given

extern "C" void ps5px_log(const char* format, ...)
{
	va_list args;
	va_start(args, format);
	std::vfprintf(stderr, format, args);
	va_end(args);
	std::fputc('\n', stderr);
}
extern "C" void ps5px_notify(const char* message)
{
	std::lock_guard<std::mutex> lock(s_mutex);
	s_plain.emplace_back(message);
}
extern "C" const char* ps5px_title_dir(void)
{
	return "/nonexistent";
}

namespace
{
constexpr uint32_t kCapacity = 16384;
constexpr size_t kBefore = 5000; // the made-up program's bytes before its slot

bool Has(const std::string& text, const std::string& part)
{
	return text.find(part) != std::string::npos;
}

std::string Id(const std::string& json)
{
	const std::string key = "\"localNotificationId\":\"";
	const size_t at = json.find(key);
	return at == std::string::npos ? "" : json.substr(at + key.size(), json.find('"', at + key.size()) - at - key.size());
}

std::string Number(uint32_t n)
{
	return std::string(reinterpret_cast<const char*>(&n), sizeof(n));
}

std::string MadeUpRelay()
{
	std::string program;
	for (size_t i = 0; i < kBefore; i++)
		program += static_cast<char>(i * 7);
	program += std::string("Crux2 notice slot, 16 K") + '\0' + Number(kCapacity) + Number(0) + std::string(kCapacity, '\0');
	for (size_t i = 0; i < 90000; i++)
		program += static_cast<char>(i * 13);
	return program;
}

void TestJson()
{
	// 2026-02-03 04:05:06.007 UTC
	const int64_t when = 1770091506007;
	const std::string one = PS5Notify::NoticeJson({"First", "Do it", "https://example.org/b.png", false}, when);
	const std::string id = Id(one);
	CHECK(!id.empty() && id.find_first_not_of("0123456789") == std::string::npos);
	CHECK(one == R"({"rawData":{"viewTemplateType":"InteractiveToastTemplateB","channelType":"Trophies","useCaseId":"IDC",)"
				 R"("soundEffect":"psfx_trophy_toast","toastOverwriteType":"No","isImmediate":true,"priority":100,)"
				 R"("viewData":{"icon":{"type":"Url","parameters":{"url":"https://example.org/b.png"}},)"
				 R"("message":{"body":"First"},"subMessage":{"body":"Do it"}}},)"
				 R"("createdDateTime":"2026-02-03T04:05:06.007Z","localNotificationId":")" + id + "\"}");

	const std::string all = PS5Notify::NoticeJson({"All", "", "/data/x/icon.png", true}, when);
	CHECK(Has(all, R"("soundEffect":"psfx_platinum_trophy_toast")"));
	CHECK(Has(all, R"("url":"/data/x/icon.png")"));
	CHECK(!Has(all, "subMessage"));
	CHECK(Id(all) != id);

	for (const char* picture : {"", "http://example.org/b.png", "/app0/b.png", "file:///data/b.png", "x/data/b.png"})
	{
		const std::string bare = PS5Notify::NoticeJson({"T", "D", picture, false}, when);
		CHECK(!Has(bare, "icon") && !Has(bare, "b.png"));
		CHECK(Has(bare, R"("viewData":{"message":{"body":"T"},"subMessage":{"body":"D"}})"));
	}

	const std::string odd = PS5Notify::NoticeJson({"a\"b\\c", "1\n2\t3\x01\x1f \xc3\xa9\xe2\x98\x85", "/data/\"q", false}, when);
	CHECK(Has(odd, R"("body":"a\"b\\c")"));
	CHECK(Has(odd, "\"body\":\"1\\u000a2\\u00093\\u0001\\u001f \xc3\xa9\xe2\x98\x85\""));
	CHECK(Has(odd, R"("url":"/data/\"q")"));
}

void TestFill()
{
	const std::string program = MadeUpRelay(), json = "{\"a\":1}";
	const std::string filled = PS5Notify::FillRelay(program, json);
	std::string expected = program;
	expected.replace(kBefore + 28, 4, Number(static_cast<uint32_t>(json.size())));
	expected.replace(kBefore + 32, json.size(), json);
	CHECK(filled.size() == program.size());
	CHECK(filled == expected);
	CHECK(PS5Notify::FillRelay(filled, json).empty());              // filled already
	CHECK(PS5Notify::FillRelay("", json).empty());                  // no slot
	CHECK(PS5Notify::FillRelay(std::string(9000, 'x'), json).empty());
	CHECK(PS5Notify::FillRelay(program + program, json).empty());   // which one?
	CHECK(PS5Notify::FillRelay(program.substr(0, kBefore + 26), json).empty()); // cut off
	CHECK(PS5Notify::FillRelay(program.substr(0, kBefore + 5000), json).empty());
	CHECK(PS5Notify::FillRelay(program, "").empty());
	CHECK(PS5Notify::FillRelay(program, std::string(kCapacity, 'x')).empty()); // no room for its end
	CHECK(PS5Notify::FillRelay(program, std::string(kCapacity - 1, 'x')).size() == program.size());
}

// Takes `count` programs, each up to the end of its connection, on a port the system chose.
class Loader
{
public:
	explicit Loader(int count)
	{
		m_fd = socket(AF_INET, SOCK_STREAM, 0);
		sockaddr_in at{};
		at.sin_family = AF_INET;
		at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		socklen_t size = sizeof(at);
		if (bind(m_fd, reinterpret_cast<sockaddr*>(&at), size) != 0 || listen(m_fd, 4) != 0 ||
			getsockname(m_fd, reinterpret_cast<sockaddr*>(&at), &size) != 0)
		{
			std::perror("the stand-in loader");
			std::exit(1);
		}
		port = ntohs(at.sin_port);
		m_thread = std::thread([this, count] { Run(count); });
	}
	void Finish()
	{
		m_thread.join();
		close(m_fd);
	}

	int port = 0;
	std::vector<std::string> programs;

private:
	void Run(int count)
	{
		for (int i = 0; i < count; i++)
		{
			pollfd p{m_fd, POLLIN, 0};
			if (poll(&p, 1, 10000) <= 0)
				return;
			const int fd = accept(m_fd, nullptr, nullptr);
			std::string program;
			char part[4096];
			ssize_t got;
			while ((got = read(fd, part, sizeof(part))) > 0)
				program.append(part, static_cast<size_t>(got));
			programs.push_back(program);
			// (the loader's own words are read and ignored; the payload stays a moment)
			(void)!write(fd, "started\n", 8);
			std::this_thread::sleep_for(std::chrono::milliseconds(200));
			close(fd);
		}
	}

	int m_fd = -1;
	std::thread m_thread;
};

void CheckProgram(const std::string& program, const std::string& relay, const char* title, const char* sound)
{
	CHECK(program.size() == relay.size());
	if (program.size() != relay.size())
		return;
	uint32_t length = 0;
	std::memcpy(&length, program.data() + kBefore + 28, sizeof(length));
	CHECK(length > 0 && length < kCapacity);
	const std::string json = program.substr(kBefore + 32, length);
	CHECK(Has(json, std::string("\"message\":{\"body\":\"") + title + "\"}"));
	CHECK(Has(json, std::string("\"") + sound + "\""));
	CHECK(PS5Notify::FillRelay(relay, json) == program); // nothing else was changed
}

void TestSending(const std::string& work)
{
	const std::string relay = MadeUpRelay(), path = work + "/relay.elf";
	std::FILE* const file = std::fopen(path.c_str(), "wb");
	CHECK(file && std::fwrite(relay.data(), 1, relay.size(), file) == relay.size());
	if (file)
		std::fclose(file);
	setenv("CRUX2_NOTIFY_RELAY", path.c_str(), 1);

	Loader loader(2);
	setenv("CRUX2_NOTIFY_PORT", std::to_string(loader.port).c_str(), 1);

	setenv("CRUX2_NOTIFY_OFF", "1", 1);
	CHECK(!PS5Notify::ConsoleNotificationsOn());
	CHECK(!PS5Notify::AchievementUnlocked("Off", "", ""));
	CHECK(!PS5Notify::AchievementsMastered("Off", "", ""));
	unsetenv("CRUX2_NOTIFY_OFF");
	CHECK(PS5Notify::ConsoleNotificationsOn());

	// Two, one after the other, neither before the pause after a game's loading.
	setenv("CRUX2_NOTIFY_GAP_MS", "300", 1);
	const auto start = std::chrono::steady_clock::now();
	const auto since = [&] {
		return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
	};
	PS5Notify::AchievementsGameLoaded();
	CHECK(PS5Notify::AchievementUnlocked("One", "The first", "https://example.org/1.png"));
	CHECK(PS5Notify::AchievementsMastered("Two", "The second", ""));
	CHECK(!PS5Notify::WaitUntilSent(0)); // the callers did not wait
	CHECK(PS5Notify::WaitUntilSent(10000));
	CHECK(since() >= 600);
	loader.Finish();
	CHECK(loader.programs.size() == 2);
	if (loader.programs.size() == 2)
	{
		CheckProgram(loader.programs[0], relay, "One", "psfx_trophy_toast");
		CheckProgram(loader.programs[1], relay, "Two", "psfx_platinum_trophy_toast");
	}
	CHECK(s_plain.empty());

	// Nobody listens there now. More than the backlog holds: the rest is refused, and what was
	// taken comes as plain text, in order.
	setenv("CRUX2_NOTIFY_GAP_MS", "100", 1);
	PS5Notify::AchievementsGameLoaded();
	std::vector<std::string> taken;
	for (int i = 0; i < 100; i++)
	{
		const std::string title = "N" + std::to_string(i);
		if (PS5Notify::AchievementUnlocked(title, i == 1 ? "" : "text", ""))
			taken.push_back(i == 1 ? title : title + "\ntext");
	}
	CHECK(taken.size() > 2 && taken.size() < 100);
	CHECK(PS5Notify::WaitUntilSent(30000));
	{
		std::lock_guard<std::mutex> lock(s_mutex);
		CHECK(s_plain == taken);
	}
	CHECK(!PS5Notify::AchievementUnlocked("Later", "", ""));
	CHECK(!PS5Notify::AchievementsMastered("Later", "", ""));
	CHECK(PS5Notify::WaitUntilSent(0));
	std::lock_guard<std::mutex> lock(s_mutex);
	CHECK(s_plain.size() == taken.size());
}
} // namespace

int main(int argc, char** argv)
{
	if (argc != 2)
	{
		std::fprintf(stderr, "usage: notify_test <work folder>\n");
		return 2;
	}
	TestJson();
	TestFill();
	TestSending(argv[1]);
	std::printf("%s\n", s_failures ? "FAILED" : "ok");
	return s_failures ? 1 : 0;
}
