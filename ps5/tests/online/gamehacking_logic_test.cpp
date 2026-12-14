// Crux2 - tests of ps5_gamehacking_logic.h (cheats from GameHacking.org): the list's rows, the game
// page's code ids, the export's form, Cloudflare's pages told apart.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The pages here are made up in the shapes the site's have (rows of a game link and its serial,
// checkboxes named codID[]); no page of the site is copied.

#include "ps5_gamehacking_logic.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace PS5GameHacking;

static int s_run = 0, s_failed = 0;

#define CHECK(x)                                                         \
	do                                                                   \
	{                                                                    \
		s_run++;                                                         \
		if (!(x))                                                        \
		{                                                                \
			s_failed++;                                                  \
			std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #x); \
		}                                                                \
	} while (0)

static void Serials()
{
	CHECK(NormalSerial("SLUS-20218") == "SLUS-20218");
	CHECK(NormalSerial("slus_202.18") == "SLUS-20218");
	CHECK(NormalSerial(" SLES 54658 ") == "SLES-54658");
	CHECK(NormalSerial("SLES54658") == "SLES-54658");
	CHECK(NormalSerial("SLUS-2021").empty());
	CHECK(NormalSerial("SLUS-202188").empty());
	CHECK(NormalSerial("XSLUS-20218").empty());
	CHECK(NormalSerial("").empty());
	const std::vector<std::string> in = SerialsIn("SLES_546.58, SLES-54658 / SCES-50354 (ASLUS-12345) SLUS-20218GH");
	CHECK(in.size() == 2 && in[0] == "SLES-54658" && in[1] == "SCES-50354");
}

static void Titles()
{
	CHECK(SearchTitle("A Game (USA) [Greatest Hits]") == "A Game");
	CHECK(SearchTitle("  Two   Words  ") == "Two Words");
	CHECK(SearchTitle("(Only brackets)").empty());
	const std::vector<std::string> s = Searches({"A Game: The Sequel (Europe)", "a game: the sequel"});
	CHECK(s.size() == 2 && s[0] == "A Game: The Sequel" && s[1] == "A Game");
	const std::vector<std::string> one = Searches({"Plain"});
	CHECK(one.size() == 1 && one[0] == "Plain");
	CHECK(Searches({"", "()"}).empty());
	CHECK(SearchUrl("Ratchet & Clank: Up") == "https://gamehacking.org/system/ps2/Ratchet%20%26%20Clank%3A%20Up");
	CHECK(GameUrl("42") == "https://gamehacking.org/game/42");
}

static void Rows()
{
	const std::string html =
		"<table><tr><th>Title</th><th>Serial</th></tr>\n"
		"<tr><td><a href=\"/game/42\">(PAL-M5)</a></td><td>SLES_546.58</td><td>0K</td><td>A1B2C3D4</td><td>12</td></tr>\n"
		"<tr>\n  <td><a href=\"/game/43\"> A Game (USA) </a></td>\n  <td> SLUS-20218 </td>\n</tr>\n"
		"<tr><td><a href=\"/game/44\">Other</a></td><td>SLUS-20218, SLUS-29999</td></tr>"
		"<tr><td><a href=\"/game/45x\">Not a game link</a></td><td>SLUS-20218</td></tr>"
		"<tr><td><a href=\"/game/46\" title=\"SLUS-20218\">Serial only in an attribute</a></td><td>none</td></tr>"
		"<tr><td><a href=\"/game/42\">Same page again</a></td><td>SLES-54658</td></tr>"
		"</table>";
	const std::vector<Row> rows = ParseRows(html);
	CHECK(rows.size() == 5);
	CHECK(rows.size() > 0 && rows[0].id == "42" && rows[0].label == "(PAL-M5)" && rows[0].serials.size() == 1 && rows[0].serials[0] == "SLES-54658");
	CHECK(rows.size() > 1 && rows[1].id == "43" && rows[1].label == "A Game (USA)");
	CHECK(rows.size() > 3 && rows[3].id == "46" && rows[3].serials.empty());
	const std::vector<std::string> us = PagesFor(rows, "SLUS_202.18");
	CHECK(us.size() == 2 && us[0] == "43" && us[1] == "44");
	const std::vector<std::string> eu = PagesFor(rows, "SLES-54658");
	CHECK(eu.size() == 1 && eu[0] == "42");
	CHECK(PagesFor(rows, "SCUS-97265").empty());
	CHECK(PagesFor(rows, "not one").empty());
	CHECK(ParseRows("").empty());
	CHECK(ParseRows("<tr><td>no link</td></tr>").empty());
}

static void Codes()
{
	const std::string page =
		"<label for=\"code455501\">\n  <input id=\"code455501\" type=\"checkbox\" value=\"455501\" name=\"codID[]\" autocomplete=\"off\"/> Infinite Things</label>\n"
		"<input type=\"checkbox\" name=\"codID[]\" value=\"455500\"/>\n"
		"<input id=\"x\" type=\"checkbox\" value=\"455501\" name=\"codID[]\"/>\n"
		"<input type=\"hidden\" value=\"999\" name=\"other\"/>\n"
		"<input type=\"checkbox\" name=\"codID[]\"/>\n";
	const std::vector<std::string> ids = CodeIds(page);
	CHECK(ids.size() == 2 && ids[0] == "455501" && ids[1] == "455500");
	CHECK(CodeIds("<p>no codes</p>").empty());
	CHECK(ExportForm(ids, "SLUS-20218", "43") == "format=PCSX2&codID=455501%2C455500&filename=SLUS-20218&sysID=16&gamID=43&download=true");
	CHECK(ExportForm({}, "SLUS-20218", "43") == "format=PCSX2&codID=&filename=SLUS-20218&sysID=16&gamID=43&download=true");
	CHECK(HasCodes("[Player\\Infinite Health]\nauthor=someone\npatch=1,EE,2019ABD0,word,00000004\n"));
	CHECK(!HasCodes("// nothing here\n"));
	CHECK(!HasCodes("<html>patch=</html>"));
}

static void Cloudflare()
{
	const std::string challenge = "<!DOCTYPE html><html><head><title>Just a moment...</title></head><body>"
								  "<script src=\"/cdn-cgi/challenge-platform/h/b/orchestrate/chl_page/v1\"></script></body></html>";
	const std::string block = "<html><head><title>Attention Required! | Cloudflare</title></head><body><div id=\"cf-error-details\"></div></body></html>";
	CHECK(IsBlocked(403, " cloudflare\r\n", challenge));
	CHECK(IsBlocked(200, "", challenge));
	CHECK(IsBlocked(403, "", block));
	CHECK(IsBlocked(403, " cloudflare\r\n", "<html>denied</html>"));
	CHECK(IsBlocked(503, " Cloudflare\r\n", ""));
	CHECK(!IsBlocked(200, " cloudflare\r\n", "<html><title>A Game Cheats - GameHacking.org</title></html>"));
	CHECK(!IsBlocked(404, " cloudflare\r\n", "<html>not found</html>"));
	CHECK(!IsBlocked(403, " nginx\r\n", "<html>forbidden</html>"));
}

int main()
{
	Serials();
	Titles();
	Rows();
	Codes();
	Cloudflare();
	std::printf("gamehacking: %d of %d checks passed\n", s_run - s_failed, s_run);
	return s_failed == 0 ? 0 : 1;
}
