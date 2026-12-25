// Crux2 - RetroAchievements' unlocks announced by the console itself (ps5_notify.cpp).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The notice's JSON has the layout of the payload SDK's samples/notify/main.c. PCSX2's
// Achievements.cpp calls the four functions below on the emulation thread; none of them waits.

#pragma once

#include <cstdint>
#include <string>

namespace PS5Notify
{
/// [Achievements] ConsoleNotifications (on unless switched off).
bool ConsoleNotificationsOn();

/// One achievement earned, or all of the game's. `picture`: an https address, or a file under
/// /data/; anything else is left out. True: the console announces it, and PCSX2 need not. False: the
/// setting is off, or the console could not show an earlier one.
bool AchievementUnlocked(const std::string& title, const std::string& description, const std::string& picture);
bool AchievementsMastered(const std::string& title, const std::string& text, const std::string& picture);

/// A game's achievements were just loaded: notices wait some seconds, or they lose their picture.
void AchievementsGameLoaded();

// ---- for the tests

struct Notice
{
	std::string title, text, picture;
	bool platinum = false;
};

/// The notice as sceNotificationSend takes it. `unix_ms`: when it was made.
std::string NoticeJson(const Notice& notice, int64_t unix_ms);

/// The relay program with `json` put in its slot; empty when it has no slot or the JSON is too long.
std::string FillRelay(std::string program, const std::string& json);

/// Waits until everything asked for was sent, at most `wait_ms`.
bool WaitUntilSent(int wait_ms);
} // namespace PS5Notify
