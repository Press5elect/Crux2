// Crux2 - guitar controllers' USB reports, read without the console.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0+
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// Included by ps5_usbpad_logic.h. The layouts and IDs are from public descriptions: PlasticBand's
// instrument documents (github.com/TheNathannator/PlasticBand, Docs/Instruments/5-Fret Guitar), the
// ID lists of Linux (hid-ids.h, xpad.c) and SDL (SDL_joystick.c), and a capture of a CRKD guitar in
// its P3 mode published by its owner (github.com/MyNameIsAwoo/CHEncore-PS5 issue 2).
//
//  * PS3, the first maker's (12ba:0100; a CRKD Les Paul's P3 mode): 27 bytes. Yellow is Square and
//    blue Triangle; the whammy is byte 5 from 0x80 (at rest) up; the tilt is an acceleration in bytes
//    19-20, and in some guitars also button 6.
//  * PS3 and Wii, the other family's (12ba:0200, 1bad:0004, 1bad:3010): the same report with yellow
//    and blue the other way round, the whammy from 0, and the tilt on button 6.
//  * Xbox 360 (subtypes 6, 7 and 11, or by ID): the pad's usual report. A B X Y LB are green, red,
//    yellow, blue, orange; the whammy is the right stick's X from its lowest value, the tilt its Y.
//  * PS4 and PS5: 64 bytes with id 1; frets, whammy and tilt have bytes of their own.
//  * Phone: a CRKD Les Paul Xbox edition on its phone position (0351:5500), 9 bytes without an id, as
//    captured by an owner (github.com/nathanlong85/ps2-controller-adapter): buttons 1, 2, 5, 4 and 7 are
//    green, red, yellow, blue and orange, the strum is the hat, held up is the hat's left, the whammy
//    is byte 7. Another owner's log (issue 42) has the Xbox button as button 13, and the whammy in
//    byte 5: 0x80 until that button was pressed once, then from 0. Both bytes are read.

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace PS5GuitarLogic
{
	enum class Kind : uint8_t
	{
		None,
		Ps3Square, // yellow on Square
		Ps3Triangle, // yellow on Triangle
		Xbox360,
		Ps4,
		Ps5,
		Phone,
	};

	struct Guitar
	{
		bool green = false, red = false, yellow = false, blue = false, orange = false;
		bool strum_up = false, strum_down = false, left = false, right = false;
		bool select = false, start = false, home = false;
		bool tilt = false; // held up
		float whammy = 0.0f; // 0 at rest to 1
	};

	/// What the tilt was, for the gap between "held up" and "down again".
	struct Memory
	{
		bool tilt = false;
		bool bar_awake = false; // Phone: byte 5 has left the middle it is in before the guitar is woken
	};

	/// A guitar's kind by its USB IDs; `xbox_subtype` is the Xbox 360 interface's (0: not known).
	/// `has_report_ids`: its HID reports start with an id, as the PS4's and PS5's do (a CRKD in its
	/// phone mode has a PS4 guitar's ID and a plain pad's reports).
	inline Kind KindOf(uint16_t vendor, uint16_t product, bool xbox360_interface, uint8_t xbox_subtype, bool has_report_ids)
	{
		struct Entry
		{
			uint16_t vendor, product;
			Kind kind;
		};
		static constexpr Entry known[] = {
			{0x12ba, 0x0100, Kind::Ps3Square}, {0x1430, 0x474c, Kind::Ps3Square}, //
			{0x12ba, 0x0200, Kind::Ps3Triangle}, {0x1bad, 0x0004, Kind::Ps3Triangle}, {0x1bad, 0x3010, Kind::Ps3Triangle}, //
			{0x0351, 0x1000, Kind::Xbox360}, {0x0351, 0x2000, Kind::Xbox360}, // CRKD Les Paul, the Xbox editions
			{0x3651, 0x1000, Kind::Xbox360}, {0x3651, 0x6000, Kind::Xbox360}, // CRKD, PC mode
			{0x1430, 0x4748, Kind::Xbox360}, {0x1bad, 0x0002, Kind::Xbox360}, {0x0738, 0x9806, Kind::Xbox360}, //
			{0x0738, 0x8261, Kind::Ps4}, {0x0e6f, 0x0173, Kind::Ps4}, {0x0e6f, 0x024a, Kind::Ps4}, //
			{0x3651, 0x1500, Kind::Ps4}, {0x3651, 0x5500, Kind::Ps4}, // CRKD
			{0x0351, 0x5500, Kind::Phone}, // CRKD Les Paul, the Xbox edition on its phone position
			{0x0e6f, 0x0249, Kind::Ps5}, {0x3651, 0x1600, Kind::Ps5}, {0x3651, 0x5600, Kind::Ps5}, //
		};
		if (xbox360_interface && (xbox_subtype == 0x06 || xbox_subtype == 0x07 || xbox_subtype == 0x0b))
			return Kind::Xbox360;
		const auto it = std::find_if(std::begin(known), std::end(known),
			[&](const Entry& e) { return e.vendor == vendor && e.product == product; });
		if (it == std::end(known) || (it->kind == Kind::Xbox360) != xbox360_interface)
			return Kind::None;
		if ((it->kind == Kind::Ps4 || it->kind == Kind::Ps5) && !has_report_ids)
			return Kind::None;
		if (it->kind == Kind::Phone && has_report_ids)
			return Kind::None;
		return it->kind;
	}

	/// The CRKD Les Paul Xbox edition on its PC setting, by its owner's report (issue 42): it sends no
	/// input until its Xbox button was pressed once, and yellow is Y and blue X (0x80 and 0x40), where
	/// the older makers' guitars have yellow on X.
	/// On its phone setting it waits for that button too.
	inline bool WaitsForGuide(uint16_t vendor, uint16_t product)
	{
		return vendor == 0x0351 && (product == 0x1000 || product == 0x5500);
	}
	inline bool IsXboxEditionLesPaul(uint16_t vendor, uint16_t product) { return vendor == 0x0351 && product == 0x1000; }

	inline const char* KindName(Kind kind)
	{
		switch (kind)
		{
			case Kind::Ps3Square: return "PS3 guitar, yellow on Square";
			case Kind::Ps3Triangle: return "PS3 guitar, yellow on Triangle";
			case Kind::Xbox360: return "Xbox 360 guitar";
			case Kind::Ps4: return "PS4 guitar";
			case Kind::Ps5: return "PS5 guitar";
			case Kind::Phone: return "guitar in its phone mode";
			default: return "not a guitar";
		}
	}

	namespace detail
	{
		/// The hat: 0 up, clockwise to 7; anything else is centred (8, 15 or 31 by the guitar).
		inline void Hat(uint8_t hat, Guitar* g)
		{
			g->strum_up = hat == 0 || hat == 1 || hat == 7;
			g->right = hat >= 1 && hat <= 3;
			g->strum_down = hat >= 3 && hat <= 5;
			g->left = hat >= 5 && hat <= 7;
		}

		/// Up past `on`; down again only below `off`, so that a value at the edge does not chatter.
		inline bool Tilt(int value, int on, int off, Memory* memory)
		{
			memory->tilt = memory->tilt ? value > off : value >= on;
			return memory->tilt;
		}

		inline float Travel(int value, int rest, int full)
		{
			const float t = std::clamp(static_cast<float>(value - rest) / static_cast<float>(full - rest), 0.0f, 1.0f);
			return t < 0.04f ? 0.0f : t; // a bar that does not come all the way back
		}

		inline void Frets(uint8_t bits, Guitar* g)
		{
			g->green |= (bits & 0x01) != 0;
			g->red |= (bits & 0x02) != 0;
			g->yellow |= (bits & 0x04) != 0;
			g->blue |= (bits & 0x08) != 0;
			g->orange |= (bits & 0x10) != 0;
		}
	} // namespace detail

	/// One input report. False: not one this kind sends (nothing changes).
	inline bool Decode(Kind kind, const uint8_t* d, size_t size, Memory* memory, Guitar* out)
	{
		Guitar g;
		switch (kind)
		{
			case Kind::Ps3Square:
			case Kind::Ps3Triangle:
			{
				if (size < 7)
					return false;
				const bool square = kind == Kind::Ps3Square;
				const bool first = (d[0] & 0x01) != 0, fourth = (d[0] & 0x08) != 0; // Square, Triangle
				g.green = d[0] & 0x02;
				g.red = d[0] & 0x04;
				g.yellow = square ? first : fourth;
				g.blue = square ? fourth : first;
				g.orange = d[0] & 0x10;
				g.select = d[1] & 0x01;
				g.start = d[1] & 0x02;
				g.home = d[1] & 0x10;
				detail::Hat(d[2] & 0x1f, &g);
				// The second family's bar goes to 0x7f by itself when it has not moved for a while.
				g.whammy = square ? detail::Travel(d[5], 0x80, 0xff) : (d[5] == 0x7f ? 0.0f : detail::Travel(d[5], 0, 0xff));
				g.tilt = d[0] & 0x20;
				if (square && size >= 21)
				{
					// 0x200 lying flat, 0x180 straight up. (Out of range: no such sensor.)
					const int x = d[19] | (d[20] << 8);
					if (x >= 0x100 && x <= 0x300 && detail::Tilt(0x200 - x, 90, 64, memory)) // about 45 and 30 degrees
						g.tilt = true;
				}
				break;
			}
			case Kind::Xbox360:
			{
				if (size < 14 || d[0] != 0x00 || d[1] < 0x14)
					return false;
				const auto s16 = [d](size_t at) { return static_cast<int>(static_cast<int16_t>(d[at] | (d[at + 1] << 8))); };
				g.strum_up = d[2] & 0x01;
				g.strum_down = d[2] & 0x02;
				g.left = d[2] & 0x04;
				g.right = d[2] & 0x08;
				g.start = d[2] & 0x10;
				g.select = d[2] & 0x20;
				g.orange = d[3] & 0x01;
				g.home = d[3] & 0x04;
				g.green = d[3] & 0x10;
				g.red = d[3] & 0x20;
				g.yellow = d[3] & 0x40;
				g.blue = d[3] & 0x80;
				// (Exactly 0: a bar that has not reported yet, not one half pressed.)
				g.whammy = s16(10) == 0 ? 0.0f : detail::Travel(s16(10), -32768, 32767);
				g.tilt = detail::Tilt(s16(12), 20000, 14000, memory);
				break;
			}
			case Kind::Ps4:
			case Kind::Ps5:
			{
				const size_t buttons = kind == Kind::Ps5 ? 8 : 5, extra = kind == Kind::Ps5 ? 41 : 44;
				if (size < extra + 4 || d[0] != 0x01)
					return false;
				detail::Hat(d[buttons] & 0x0f, &g);
				g.blue = d[buttons] & 0x10;
				g.green = d[buttons] & 0x20;
				g.red = d[buttons] & 0x40;
				g.yellow = d[buttons] & 0x80;
				g.orange = d[buttons + 1] & 0x01;
				g.select = d[buttons + 1] & 0x10;
				g.start = d[buttons + 1] & 0x20;
				g.home = d[buttons + 2] & 0x01;
				g.whammy = detail::Travel(d[extra], 0, 0xff);
				g.tilt = detail::Tilt(d[extra + 1], 0xa0, 0x80, memory);
				detail::Frets(d[extra + 2], &g); // the upper frets
				detail::Frets(d[extra + 3], &g); // and the lower ones
				break;
			}
			case Kind::Phone:
			{
				if (size < 8)
					return false;
				const uint8_t hat = d[2] & 0x0f;
				g.green = d[0] & 0x01;
				g.red = d[0] & 0x02;
				g.blue = d[0] & 0x08;
				g.yellow = d[0] & 0x10;
				g.orange = d[0] & 0x40;
				g.select = d[1] & 0x04;
				g.start = d[1] & 0x08;
				g.home = d[1] & 0x10;
				g.strum_up = hat == 0;
				g.strum_down = hat == 4;
				g.tilt = hat == 6;
				memory->bar_awake |= d[5] < 0x40;
				g.whammy = std::max(detail::Travel(d[7], 0, 0xff), memory->bar_awake ? detail::Travel(d[5], 0, 0xff) : 0.0f);
				break;
			}
			default: return false;
		}
		*out = g;
		return true;
	}
} // namespace PS5GuitarLogic
