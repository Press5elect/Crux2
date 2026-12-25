// Crux2 - posts one console notification for the title (sent by ps5/frontend/ps5_notify.cpp).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// A payload for the payload loader on port 9021, for when the console refuses the title
// libSceNotification. The title writes the notice's JSON into the slot below, in its copy of this
// program, and sends the program. sceNotificationSend as the payload SDK's samples/notify has it.

#include <stdbool.h>
#include <stdint.h>
#include <unistd.h>

#define USER_SYSTEM 0xFE
#define TEXT_BYTES (16 * 1024)
#define STAY_SECONDS 3

int sceNotificationSend(int userId, bool isLogged, const char* payload);

// The same layout as in ps5_notify.cpp. Initialised, so all of it is in the file; volatile, so what
// the title wrote is read and not what was built.
struct notice_slot
{
	char magic[24];
	uint32_t capacity;
	uint32_t length;
	char text[TEXT_BYTES];
};

__attribute__((used, section(".data"))) static volatile struct notice_slot s_slot = {
	.magic = "Crux2 notice slot, 16 K",
	.capacity = TEXT_BYTES,
	.length = 0,
	.text = {0},
};

int main(void)
{
	const uint32_t length = s_slot.length;
	if (length == 0 || length > s_slot.capacity - 1)
		return 1;
	const int result = sceNotificationSend(USER_SYSTEM, true, (const char*)s_slot.text);
	// The library posts from a thread of its own: it gets the time, and nothing is unloaded under it.
	sleep(STAY_SECONDS);
	_exit(result == 0 ? 0 : 1);
}
