// Crux2 - cheats from GameHacking.org: what is read of its pages and what is sent to it.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// GameHacking.org keeps the codes of the old cheat devices (CodeBreaker, Action Replay MAX, ...),
// many of them encrypted; its own export writes a game's codes as a PCSX2 .pnach, decrypted. It
// has no API: for one game, when its user asks (never for all games at once), the console
//
//   1. asks the PlayStation 2 list for the game's title (gamehacking.org/system/ps2/<title>): rows
//      of a game page and its serial;
//   2. keeps the rows whose serial is the game's, exactly;
//   3. reads that game page for the ids of its codes (the checkboxes "codID[]");
//   4. asks the export (/inc/sub.exportCodes.php) for them as PCSX2 text.
//
// A few seconds between requests: this is someone's server (ps5_online.cpp). The site is behind
// Cloudflare, which can answer a program with a browser check instead of the page: that is told
// apart (IsBlocked) and said plainly.
//
// Nothing of PCSX2 or the console here: ps5/tests/feature/gamehacking_test.cpp runs it on a PC.

#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace PS5GameHacking
{
inline constexpr const char* BASE = "https://gamehacking.org";
inline constexpr const char* SYSTEM_ID = "16"; // GameHacking's id of the PlayStation 2
inline constexpr unsigned MOST_PAGES = 2;      // game pages read (and exports asked) for one game
inline constexpr unsigned MOST_SEARCHES = 2;   // spellings of the title asked for

namespace detail
{
inline bool IsUpper(char c) { return c >= 'A' && c <= 'Z'; }
inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }
inline char Up(char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }

inline std::string Lower(std::string_view s)
{
	std::string out(s);
	for (char& c : out)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return out;
}

// A serial at `at` ("SLUS-20218", "SLUS_202.18", "slus20218"): its length, 0 when none is there;
// `out` gets it as "SLUS-20218".
inline size_t SerialAt(std::string_view s, size_t at, std::string* out)
{
	size_t i = at;
	std::string letters;
	while (i < s.size() && letters.size() < 4 && std::isalpha(static_cast<unsigned char>(s[i])))
		letters.push_back(Up(s[i++]));
	if (letters.size() != 4 || (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))))
		return 0;
	if (i < s.size() && (s[i] == '-' || s[i] == '_' || s[i] == ' '))
		i++;
	std::string digits;
	while (i < s.size() && digits.size() < 5)
	{
		if (IsDigit(s[i]))
			digits.push_back(s[i++]);
		else if (s[i] == '.' && digits.size() == 3)
			i++;
		else
			break;
	}
	// (Not one followed by more of a word: "SLUS-20218GH" is another entry's.)
	if (digits.size() != 5 || (i < s.size() && std::isalnum(static_cast<unsigned char>(s[i]))))
		return 0;
	*out = letters + "-" + digits;
	return i - at;
}

} // namespace detail

/// "SLUS-20218" of "slus_202.18" and the like; empty when it is not a serial.
inline std::string NormalSerial(std::string_view s)
{
	while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
		s.remove_prefix(1);
	while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
		s.remove_suffix(1);
	std::string out;
	return (detail::SerialAt(s, 0, &out) == s.size() && !s.empty()) ? out : std::string();
}

/// Every serial written in a piece of text, in order, once each.
inline std::vector<std::string> SerialsIn(std::string_view text)
{
	std::vector<std::string> out;
	for (size_t i = 0; i < text.size(); i++)
	{
		if (!std::isalpha(static_cast<unsigned char>(text[i])) || (i > 0 && std::isalnum(static_cast<unsigned char>(text[i - 1]))))
			continue;
		std::string serial;
		if (const size_t n = detail::SerialAt(text, i, &serial); n > 0)
		{
			if (std::find(out.begin(), out.end(), serial) == out.end())
				out.push_back(serial);
			i += n - 1;
		}
	}
	return out;
}

/// The title as the search is asked it: without what is in brackets ("(USA)", "[Greatest Hits]"),
/// spaces made single; empty when nothing is left.
inline std::string SearchTitle(std::string_view title)
{
	std::string out;
	int depth = 0;
	for (char c : title)
	{
		if (c == '(' || c == '[')
			depth++;
		else if ((c == ')' || c == ']') && depth > 0)
			depth--;
		else if (depth == 0)
			out.push_back(std::isspace(static_cast<unsigned char>(c)) ? ' ' : c);
	}
	std::string single;
	for (char c : out)
	{
		if (c == ' ' && (single.empty() || single.back() == ' '))
			continue;
		single.push_back(c);
	}
	while (!single.empty() && (single.back() == ' ' || single.back() == '-'))
		single.pop_back();
	return single;
}

/// The spellings to search for, best first, at most MOST_SEARCHES: each title given, then the part
/// before a subtitle (": ", " - ").
inline std::vector<std::string> Searches(const std::vector<std::string>& titles)
{
	std::vector<std::string> out;
	const auto add = [&out](const std::string& t) {
		if (t.size() >= 2 && std::none_of(out.begin(), out.end(), [&](const std::string& o) { return detail::Lower(o) == detail::Lower(t); }))
			out.push_back(t);
	};
	for (const std::string& t : titles)
		add(SearchTitle(t));
	for (const std::string& t : titles)
	{
		const std::string s = SearchTitle(t);
		for (const char* cut : {": ", " - "})
		{
			if (const size_t at = s.find(cut); at != std::string::npos && at >= 3)
				add(s.substr(0, at));
		}
	}
	if (out.size() > MOST_SEARCHES)
		out.resize(MOST_SEARCHES);
	return out;
}

/// An address's part, percent-encoded (letters, digits and -._~ as they are).
inline std::string Encode(std::string_view s)
{
	static const char* const HEX = "0123456789ABCDEF";
	std::string out;
	for (unsigned char c : s)
	{
		if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~')
			out.push_back(static_cast<char>(c));
		else
		{
			out.push_back('%');
			out.push_back(HEX[c >> 4]);
			out.push_back(HEX[c & 15]);
		}
	}
	return out;
}

inline std::string SearchUrl(std::string_view title)
{
	return std::string(BASE) + "/system/ps2/" + Encode(title);
}

inline std::string GameUrl(std::string_view id)
{
	return std::string(BASE) + "/game/" + std::string(id);
}

inline std::string ExportUrl()
{
	return std::string(BASE) + "/inc/sub.exportCodes.php";
}

/// One row of the list: a game page and the serials written in its row.
struct Row
{
	std::string id;                   // "70123" (gamehacking.org/game/70123)
	std::string label;                // what its link says ("(PAL-M5)", a title)
	std::vector<std::string> serials; // "SLUS-20218"
};

/// The rows of a list page (<tr> ... <a href="/game/ID"> ... a serial ... </tr>).
inline std::vector<Row> ParseRows(std::string_view html)
{
	std::vector<Row> rows;
	size_t at = 0;
	for (;;)
	{
		size_t start = html.find("<tr", at);
		if (start == std::string_view::npos)
			break;
		size_t end = html.find("</tr>", start);
		if (end == std::string_view::npos)
			end = html.size();
		const std::string_view tr = html.substr(start, end - start);
		at = end;
		const size_t href = tr.find("href=\"/game/");
		if (href == std::string_view::npos)
			continue;
		size_t i = href + 12;
		std::string id;
		while (i < tr.size() && detail::IsDigit(tr[i]))
			id.push_back(tr[i++]);
		if (id.empty() || i >= tr.size() || (tr[i] != '"' && tr[i] != '/' && tr[i] != '?' && tr[i] != '#'))
			continue;
		Row row;
		row.id = id;
		size_t close = 0;
		if (const size_t gt = tr.find('>', i); gt != std::string_view::npos)
		{
			const size_t lt = tr.find('<', gt);
			if (lt != std::string_view::npos)
			{
				std::string label(tr.substr(gt + 1, lt - gt - 1));
				while (!label.empty() && std::isspace(static_cast<unsigned char>(label.back())))
					label.pop_back();
				label.erase(0, std::min(label.size(), label.find_first_not_of(" \t\r\n")));
				row.label = label;
			}
			close = gt;
		}
		// (Only what is not in a tag: a serial in an address or an attribute is not the row's.)
		std::string text;
		bool in_tag = false;
		for (size_t k = close; k < tr.size(); k++)
		{
			if (tr[k] == '<')
				in_tag = true, text.push_back(' ');
			else if (tr[k] == '>')
				in_tag = false;
			else if (!in_tag)
				text.push_back(tr[k]);
		}
		row.serials = SerialsIn(text);
		rows.push_back(std::move(row));
	}
	return rows;
}

/// The game pages of the rows that have the serial, in order, once each, at most MOST_PAGES.
inline std::vector<std::string> PagesFor(const std::vector<Row>& rows, std::string_view serial)
{
	const std::string want = NormalSerial(serial);
	std::vector<std::string> out;
	if (want.empty())
		return out;
	for (const Row& r : rows)
	{
		if (std::find(r.serials.begin(), r.serials.end(), want) != r.serials.end() &&
			std::find(out.begin(), out.end(), r.id) == out.end() && out.size() < MOST_PAGES)
			out.push_back(r.id);
	}
	return out;
}

/// The ids of the codes on a game page (<input ... value="455501" name="codID[]" ...>), once each.
inline std::vector<std::string> CodeIds(std::string_view html)
{
	std::vector<std::string> out;
	size_t at = 0;
	for (;;)
	{
		const size_t name = html.find("name=\"codID[]\"", at);
		if (name == std::string_view::npos)
			break;
		at = name + 1;
		const size_t open = html.rfind('<', name);
		const size_t close = html.find('>', name);
		if (open == std::string_view::npos || close == std::string_view::npos)
			continue;
		const std::string_view tag = html.substr(open, close - open);
		const size_t value = tag.find("value=\"");
		if (value == std::string_view::npos)
			continue;
		std::string id;
		for (size_t i = value + 7; i < tag.size() && detail::IsDigit(tag[i]); i++)
			id.push_back(tag[i]);
		if (!id.empty() && std::find(out.begin(), out.end(), id) == out.end())
			out.push_back(id);
	}
	return out;
}

/// The export's form, as the game page's "Export" sends it (application/x-www-form-urlencoded).
/// `ids` empty: every code of the game.
inline std::string ExportForm(const std::vector<std::string>& ids, std::string_view serial, std::string_view game_id)
{
	std::string joined;
	for (const std::string& id : ids)
		joined += (joined.empty() ? "" : ",") + id;
	return "format=PCSX2&codID=" + Encode(joined) + "&filename=" + Encode(serial) + "&sysID=" + SYSTEM_ID + "&gamID=" +
		   Encode(game_id) + "&download=true";
}

/// Whether an answer is Cloudflare's browser check or block page instead of the site's.
inline bool IsBlocked(long status, std::string_view server, std::string_view body)
{
	const std::string head = detail::Lower(body.substr(0, 4096));
	const bool page = head.find("<title>just a moment") != std::string::npos ||
					  head.find("<title>attention required") != std::string::npos ||
					  head.find("/cdn-cgi/challenge-platform/") != std::string::npos ||
					  head.find("cf-error-details") != std::string::npos ||
					  head.find("_cf_chl_opt") != std::string::npos;
	if (page)
		return true;
	return (status == 403 || status == 503 || status == 429) && detail::Lower(server).find("cloudflare") != std::string::npos;
}

/// Whether an export holds codes (a section and a patch line).
inline bool HasCodes(std::string_view text)
{
	return text.find("patch=") != std::string_view::npos && text.find('[') != std::string_view::npos;
}
} // namespace PS5GameHacking
