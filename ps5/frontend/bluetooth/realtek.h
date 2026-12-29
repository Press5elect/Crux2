// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Press5elect
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Cemu-PS5 by Press5elect"; see NOTICE.
//
// Crux2, from Cemu-PS5 (by Press5elect) - Realtek's Bluetooth chips. What such a chip has in its ROM is not enough to work with: at each power-up it
// needs a firmware, which is kept in memory until the adapter loses its power. How that goes is not documented by Realtek;
// it was learned from Linux's btrtl driver and from Dolphin (NOTICE).
//
// A firmware file ("Realtech", the first kind) has a head: the signature, the version (4 bytes), the number of programs
// (2); then for each program the chip's cut it is for (2 bytes each), its length (2 each) and where it is (4 each). It is
// read backwards from its end for the number of the project it belongs to. A program's last four bytes are the version's.
// Behind the program the chip gets a second file, its configuration.
//
// Nothing of Realtek's is in this port: the files are fetched from linux-firmware (ps5_btpads_console.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ps5::bluetooth::realtek
{
	constexpr uint16_t kMaker = 0x005D;

	struct File
	{
		const char* name;	// in linux-firmware's rtl_bt
		const char* commit; // the revision of linux-firmware that has exactly this one
		size_t size;
		const char* sha256;
	};
	struct Chip
	{
		const char* name;
		// what the ROM answers to Read Local Version Information; HCI version 0: any
		uint16_t subversion, revision;
		uint8_t hci;
		uint8_t project;
		File firmware, configuration;
	};

	// The chip whose ROM answers this, or null: it runs a firmware already, or it is none of those that are known.
	const Chip* Find(uint16_t subversion, uint16_t revision, uint8_t hci);
	// A Realtek ROM's own number, of whatever chip: without a firmware it is of no use.
	bool IsRom(uint16_t subversion);
	// What is to be loaded into a chip of this cut (its answer to "read ROM version"); empty and `why` when the file has nothing for it.
	std::vector<uint8_t> Program(const Chip& chip, uint8_t cut, const std::vector<uint8_t>& firmware, const std::vector<uint8_t>& configuration, std::string& why);
	// The parameters of the load command's nth call; `last` is set with the final one.
	std::vector<uint8_t> Piece(const std::vector<uint8_t>& program, size_t n, bool& last);
}
