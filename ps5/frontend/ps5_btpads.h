// Crux2 - DualShock 3 pads by Bluetooth, through a USB Bluetooth adapter.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The console's own Bluetooth is not touched: an adapter in a USB port is run here from end to end
// (bluetooth/: the USB nodes, the adapter's firmware, the protocol). A pad that is connected is one more
// device of the USB pads' transport (ps5_usbpad.h), so its place, buttons with their pressure, rumble and
// light are the USB DualShock 3's.
//
// Pairing: with "Pair a PS3 controller" chosen, a DualShock 3 on a cable is told the adapter's address
// (HID feature report 0xF5) and remembered (its address is in report 0xF2). Unplugged, its PS button makes
// it call the adapter. It forgets the PlayStation 3 it was used with, until it is plugged into that again.
//
// [PS5] BluetoothPads, off by default. Not tried on a console yet.

#pragma once

#include "bluetooth/ds3_host.h"
#include "bluetooth/usb_bus.h"
#include "ps5_usbpad.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace PS5BtPads
{
	enum class Radio : uint8_t
	{
		Off, // not started
		None, // no adapter
		NoAccess, // the USB nodes cannot be looked at
		Busy, // another program has it
		Unsure, // it could be the console's own: left alone
		Starting,
		FirmwareComing,
		FirmwareMissing, // could not be fetched
		NeedsFirmware, // of a kind that is not known
		Failed,
		Ready,
	};
	const char* RadioText(Radio radio);

	enum class FirmwareAnswer : uint8_t { Here, Coming, Missing };

	/// What the console gives, or a test.
	struct Services
	{
		ps5::usb::Bus* bus = nullptr;
		std::function<std::string()> load; // the bonds' file
		std::function<bool(const std::string&)> save;
		std::function<FirmwareAnswer(const ps5::bluetooth::realtek::Chip&, std::vector<uint8_t>& firmware, std::vector<uint8_t>& configuration)> firmware;
		std::function<void(const std::string&)> tell; // a message for the player
		int look_ms = 1000; // between two looks for an adapter
	};

	struct Status
	{
		Radio radio = Radio::Off;
		std::string adapter; // vendor:product
		size_t paired = 0; // with this adapter (with any, while there is none)
		size_t connected = 0;
		bool pairing = false;
	};

	/// The transport with Bluetooth pads added. all_usb false: of the USB pads only DualShock 3s are
	/// given ([PS5] USBPads is off; they are needed on their cable to be paired).
	std::unique_ptr<PS5UsbPads::Transport> WithBluetooth(std::unique_ptr<PS5UsbPads::Transport> usb, Services services, bool all_usb);
	Services ConsoleServices(); // ps5_btpads_console.cpp

	// From any thread.
	Status GetStatus();
	void StartPairing(); // for a minute: the DualShock 3 that is on a cable, or comes to one
	void StopPairing();
	void ForgetAll();

	std::string BondsText(const std::vector<ps5::bluetooth::Bond>& bonds);
	std::vector<ps5::bluetooth::Bond> ParseBonds(const std::string& text);

	constexpr int PAIRING_SECONDS = 60;
} // namespace PS5BtPads
