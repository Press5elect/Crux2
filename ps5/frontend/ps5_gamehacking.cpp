// Crux2 - cheats from GameHacking.org: the runtime of ps5_gamehacking.h.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.

#include "ps5_gamehacking.h"
#include "ps5_gamehacking_logic.h"
#include "ps5_platform.h"

#include "Config.h"
#include "Host.h"

#include "common/FileSystem.h"
#include "common/Path.h"

#include "fmt/format.h"

#include <curl/curl.h>

#include <algorithm>
#include <ctime>
#include <sys/stat.h>
#include <unistd.h>

extern "C" void ps5px_log(const char* format, ...);

namespace PS5GameHacking
{
namespace
{
constexpr unsigned PAUSE_SECONDS = 3;               // between two requests
constexpr time_t NOTHING_KEPT_SECONDS = 7 * 24 * 60 * 60;
constexpr size_t MOST_BYTES = 4u << 20;            // a page or an export

std::string NothingPath(const std::string& serial)
{
	return Path::Combine(Path::Combine(EmuFolders::Cache, "gamehacking"), serial + ".none");
}

struct Answer
{
	bool answered = false;
	long status = 0;
	std::string server, body, error;
};

size_t ToBody(char* data, size_t size, size_t count, void* user)
{
	std::string* const body = static_cast<std::string*>(user);
	if (body->size() + size * count > MOST_BYTES)
		return 0;
	body->append(data, size * count);
	return size * count;
}

size_t ToHeaders(char* data, size_t size, size_t count, void* user)
{
	const std::string_view line(data, size * count);
	if (line.size() > 7 && (line[0] == 's' || line[0] == 'S') && (line.substr(0, 7) == "server:" || line.substr(0, 7) == "Server:"))
		*static_cast<std::string*>(user) = std::string(line.substr(7));
	return size * count;
}

// One session: its cookies (the export wants those the game page set) kept between requests,
// with a pause before each but the first.
class Session
{
public:
	Session() : m_curl(curl_easy_init()) {}
	~Session()
	{
		if (m_curl)
			curl_easy_cleanup(m_curl);
	}
	Session(const Session&) = delete;
	Session& operator=(const Session&) = delete;

	Answer Ask(const std::string& url, const std::string* form = nullptr, const std::string& referer = std::string())
	{
		Answer a;
		if (!m_curl)
		{
			a.error = "the download could not start";
			return a;
		}
		if (m_asked++ > 0)
			sleep(PAUSE_SECONDS);
		curl_easy_reset(m_curl);
		curl_easy_setopt(m_curl, CURLOPT_URL, url.c_str());
		curl_easy_setopt(m_curl, CURLOPT_USERAGENT, "Crux2 (PlayStation 5 homebrew; one game's cheats, asked by its user)");
		curl_easy_setopt(m_curl, CURLOPT_FOLLOWLOCATION, 1L);
		curl_easy_setopt(m_curl, CURLOPT_MAXREDIRS, 5L);
		curl_easy_setopt(m_curl, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(m_curl, CURLOPT_CAINFO, ps5px_ca_bundle());
		curl_easy_setopt(m_curl, CURLOPT_CONNECTTIMEOUT, 20L);
		curl_easy_setopt(m_curl, CURLOPT_TIMEOUT, 40L);
		curl_easy_setopt(m_curl, CURLOPT_ACCEPT_ENCODING, "");
		curl_easy_setopt(m_curl, CURLOPT_COOKIEFILE, ""); // (the cookie engine, in memory; reset keeps the cookies)
		curl_easy_setopt(m_curl, CURLOPT_WRITEFUNCTION, &ToBody);
		curl_easy_setopt(m_curl, CURLOPT_WRITEDATA, &a.body);
		curl_easy_setopt(m_curl, CURLOPT_HEADERFUNCTION, &ToHeaders);
		curl_easy_setopt(m_curl, CURLOPT_HEADERDATA, &a.server);
		curl_slist* headers = nullptr;
		if (!referer.empty())
		{
			headers = curl_slist_append(headers, ("Referer: " + referer).c_str());
			headers = curl_slist_append(headers, (std::string("Origin: ") + BASE).c_str());
			curl_easy_setopt(m_curl, CURLOPT_HTTPHEADER, headers);
		}
		if (form)
		{
			curl_easy_setopt(m_curl, CURLOPT_POSTFIELDS, form->c_str());
			curl_easy_setopt(m_curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(form->size()));
		}
		const CURLcode rc = curl_easy_perform(m_curl);
		curl_easy_getinfo(m_curl, CURLINFO_RESPONSE_CODE, &a.status);
		if (headers)
			curl_slist_free_all(headers);
		a.answered = (rc == CURLE_OK);
		if (!a.answered)
			a.error = (rc == CURLE_WRITE_ERROR) ? std::string("the answer was too large") : std::string(curl_easy_strerror(rc));
		return a;
	}

private:
	CURL* m_curl;
	unsigned m_asked = 0;
};

unsigned CountCheats(const std::string& pnach)
{
	unsigned n = 0;
	size_t at = 0;
	while ((at = pnach.find("\n[", at)) != std::string::npos)
	{
		n++;
		at += 2;
	}
	return n + (pnach.rfind("[", 0) == 0 ? 1 : 0);
}
} // namespace

bool Enabled()
{
	return Host::GetBaseBoolSettingValue("PS5", "GameHackingCheats", true);
}

Fetched Fetch(const std::string& serial_in, const std::vector<std::string>& titles, const std::function<void(const std::string&)>& step)
{
	Fetched f;
	const auto say = [&step](const std::string& s) {
		if (step)
			step(s);
	};
	const std::string serial = NormalSerial(serial_in);
	if (serial.empty())
	{
		f.why = "not a serial";
		return f;
	}
	const std::string nothing = NothingPath(serial);
	struct stat st;
	if (stat(nothing.c_str(), &st) == 0 && time(nullptr) - st.st_mtime < NOTHING_KEPT_SECONDS)
	{
		f.kind = Fetched::Asked;
		f.why = "nothing, asked within the week";
		return f;
	}
	const auto blocked = [&f](const Answer& a) {
		if (!IsBlocked(a.status, a.server, a.body))
			return false;
		f.kind = Fetched::Blocked;
		f.why = fmt::format("Cloudflare's check (HTTP {})", a.status);
		return true;
	};

	Session session;
	std::vector<std::string> pages;
	bool sure = true;
	for (const std::string& title : Searches(titles))
	{
		say(fmt::format("GameHacking.org: looking for \"{}\" ({})...", title, serial));
		const Answer a = session.Ask(SearchUrl(title));
		if (!a.answered)
		{
			f.kind = Fetched::NoConnection;
			f.why = a.error;
			return f;
		}
		if (blocked(a))
			return f;
		sure &= (a.status == 200 || a.status == 404);
		const std::vector<Row> rows = (a.status == 200) ? ParseRows(a.body) : std::vector<Row>();
		pages = PagesFor(rows, serial);
		ps5px_log("cheats: gamehacking.org: \"%s\": HTTP %ld, %zu rows, %zu of %s", title.c_str(), a.status, rows.size(), pages.size(), serial.c_str());
		if (!pages.empty())
			break;
	}

	if (pages.empty())
		say(fmt::format("GameHacking.org: no game of serial {} in its list.", serial));
	for (const std::string& id : pages)
	{
		say("GameHacking.org: the game found, reading its page...");
		const Answer page = session.Ask(GameUrl(id));
		if (!page.answered)
		{
			f.kind = Fetched::NoConnection;
			f.why = page.error;
			return f;
		}
		if (blocked(page))
			return f;
		if (page.status != 200)
		{
			sure = false;
			continue;
		}
		const std::vector<std::string> ids = CodeIds(page.body);
		if (ids.empty())
		{
			ps5px_log("cheats: gamehacking.org: game %s has no codes on its page", id.c_str());
			continue;
		}
		say(fmt::format("GameHacking.org: {} codes, exporting them as PCSX2 cheats...", ids.size()));
		const std::string form = ExportForm(ids, serial, id);
		const Answer out = session.Ask(ExportUrl(), &form, GameUrl(id));
		if (!out.answered)
		{
			f.kind = Fetched::NoConnection;
			f.why = out.error;
			return f;
		}
		if (blocked(out))
			return f;
		ps5px_log("cheats: gamehacking.org: game %s: %zu codes asked, HTTP %ld, %zu bytes", id.c_str(), ids.size(), out.status, out.body.size());
		sure &= (out.status == 200);
		if (out.status == 200 && HasCodes(out.body))
		{
			if (!f.pnach.empty())
				f.pnach += "\n";
			f.pnach += out.body;
		}
	}

	if (!f.pnach.empty())
	{
		f.kind = Fetched::Codes;
		f.cheats = CountCheats(f.pnach);
		return f;
	}
	f.kind = Fetched::Nothing;
	f.why = pages.empty() ? "no game of the serial in the list" : "its game page has no codes";
	// (Remembered only when every answer was the site's: an error page says nothing of the game.)
	if (sure)
	{
		FileSystem::CreateDirectoryPath(Path::Combine(EmuFolders::Cache, "gamehacking").c_str(), false);
		FileSystem::WriteStringToFile(nothing.c_str(), f.why + "\n");
	}
	return f;
}
} // namespace PS5GameHacking
