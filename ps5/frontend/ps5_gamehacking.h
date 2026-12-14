// Crux2 - cheats from GameHacking.org, for one game (ps5_gamehacking_logic.h has how).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// With [PS5] GameHackingCheats on (the default; Settings > Games and saves > Cheats: "Cheats from
// GameHacking.org"), and only from a game's own "Download cheats for this game": never for all
// games at once. A game GameHacking has nothing for is not asked again for a week
// (cache/gamehacking/<serial>.none).

#pragma once

#include <functional>
#include <string>
#include <vector>

namespace PS5GameHacking
{
/// Whether it is used ([PS5] GameHackingCheats).
bool Enabled();

struct Fetched
{
	enum Kind
	{
		Codes,        // `pnach` has them
		Nothing,      // GameHacking has no codes for the serial (remembered for a week)
		Asked,        // nothing, and it was asked within the week
		Blocked,      // Cloudflare answered instead of the site
		NoConnection, // no answer at all
	} kind = Nothing;
	std::string pnach;  // the export's text, the pages' one after another
	unsigned cheats = 0;
	std::string why;    // for the log
};

/// The codes of a game, by its serial and its titles (best first: the English one, the list's).
/// Blocks for some seconds (a pause between requests); on a thread of its own.
/// `step` (may be empty) is told each step as a sentence ("GameHacking.org: reading its 52 codes...").
Fetched Fetch(const std::string& serial, const std::vector<std::string>& titles, const std::function<void(const std::string&)>& step = {});
} // namespace PS5GameHacking
