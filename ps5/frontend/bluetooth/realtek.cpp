// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Press5elect
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Cemu-PS5 by Press5elect"; see NOTICE.
//
// Crux2, from Cemu-PS5 (by Press5elect) - Realtek's Bluetooth chips. See realtek.h.
#include "realtek.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace ps5::bluetooth::realtek
{
	namespace
	{
		constexpr size_t kHead = 14, kPerProgram = 8, kPiece = 252;
		constexpr uint8_t kEnd[] = {0x51, 0x04, 0xFD, 0x77};

		// The two that are in USB adapters: the RTL8761B (TP-Link UB500 and nearly all others sold for Bluetooth 5), and its successor.
		constexpr Chip kChips[] = {
			{"RTL8761B", 0x8761, 0x000B, 0x0A, 14,
			 {"rtl8761bu_fw.bin", "1de22a39246513ce431de0971a6376093a94c5c1", 44484, "1d7a9597349ad89344fa16c1913d3e39e9a12e966e417ca16871bc79bbe59edb"},
			 {"rtl8761bu_config.bin", "1de22a39246513ce431de0971a6376093a94c5c1", 6, "6c28a3f07c6a30ed208c4b64862a23f02b7d93543ea980edd24df16bab45095f"}},
			{"RTL8761C", 0x8761, 0x000E, 0, 51,
			 {"rtl8761cu_fw.bin", "35e542439e8aaca81fa1527fe3887afbb68a6779", 10296, "525bfa5ab9a3ed74b788f9ac494467c522a436c1bc5290ebcb05c7f920533c09"},
			 {"rtl8761cu_config.bin", "35e542439e8aaca81fa1527fe3887afbb68a6779", 11, "3142c2732470e4edcdb68edf58cc505b581e38d56b3ec09c64eddcb1d5099507"}},
		};
		constexpr uint16_t kRoms[] = {0x1200, 0x8703, 0x8723, 0x8761, 0x8821, 0x8822, 0x8851, 0x8852, 0x8922};

		size_t Le(const std::vector<uint8_t>& file, size_t at, int bytes)
		{
			size_t value = 0;
			for (int i = bytes - 1; i >= 0; --i)
				value = value << 8 | file[at + static_cast<size_t>(i)];
			return value;
		}

		// Entries of (data..., length, kind), read from the end: kind 0 with one byte is the project. -1: none.
		int Project(const std::vector<uint8_t>& file)
		{
			size_t at = file.size() - sizeof(kEnd);
			while (at >= kHead + 3)
			{
				const uint8_t kind = file[at - 1], length = file[at - 2];
				if (kind == 0xFF || length == 0)
					return -1;
				if (kind == 0 && length == 1)
					return file[at - 3];
				if (at < kHead + 2u + length)
					return -1;
				at -= 2u + length;
			}
			return -1;
		}
	}

	const Chip* Find(uint16_t subversion, uint16_t revision, uint8_t hci)
	{
		const auto found = std::find_if(std::begin(kChips), std::end(kChips), [&](const Chip& chip) {
			return chip.subversion == subversion && chip.revision == revision && (!chip.hci || chip.hci == hci);
		});
		return found == std::end(kChips) ? nullptr : &*found;
	}

	bool IsRom(uint16_t subversion) { return std::find(std::begin(kRoms), std::end(kRoms), subversion) != std::end(kRoms); }

	std::vector<uint8_t> Program(const Chip& chip, uint8_t cut, const std::vector<uint8_t>& file, const std::vector<uint8_t>& configuration, std::string& why)
	{
		if (file.size() < kHead + sizeof(kEnd) + 3 || std::memcmp(file.data(), "Realtech", 8) != 0 || std::memcmp(file.data() + file.size() - sizeof(kEnd), kEnd, sizeof(kEnd)) != 0)
		{
			why = "it is not a firmware file";
			return {};
		}
		if (const int project = Project(file); project != chip.project)
		{
			why = "it is for project " + std::to_string(project) + ", not " + std::to_string(chip.project);
			return {};
		}
		const size_t count = Le(file, 12, 2);
		if (file.size() < kHead + count * kPerProgram)
		{
			why = "it is cut off";
			return {};
		}
		for (size_t i = 0; i < count; ++i)
		{
			if (Le(file, kHead + i * 2, 2) != cut + 1u)
				continue;
			const size_t length = Le(file, kHead + count * 2 + i * 2, 2), from = Le(file, kHead + count * 4 + i * 4, 4);
			if (length < 4 || from > file.size() || length > file.size() - from)
			{
				why = "it is cut off";
				return {};
			}
			std::vector<uint8_t> program(file.begin() + static_cast<std::ptrdiff_t>(from), file.begin() + static_cast<std::ptrdiff_t>(from + length));
			std::copy_n(file.begin() + 8, 4, program.end() - 4);
			program.insert(program.end(), configuration.begin(), configuration.end());
			return program;
		}
		why = "it has nothing for cut " + std::to_string(cut);
		return {};
	}

	std::vector<uint8_t> Piece(const std::vector<uint8_t>& program, size_t n, bool& last)
	{
		const size_t from = std::min(n * kPiece, program.size()), length = std::min(program.size() - from, kPiece);
		last = length < kPiece; // as Linux does it: a program that ends with a full piece has an empty one after it
		// the pieces' numbers: 0 to 7f once, then from 1 again; the last has the highest bit
		const size_t number = n < 0x80 ? n : (n - 1) % 0x7F + 1;
		std::vector<uint8_t> piece{static_cast<uint8_t>(number | (last ? 0x80 : 0))};
		piece.insert(piece.end(), program.begin() + static_cast<std::ptrdiff_t>(from), program.begin() + static_cast<std::ptrdiff_t>(from + length));
		return piece;
	}
}
