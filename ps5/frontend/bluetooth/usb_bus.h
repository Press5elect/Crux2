// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Press5elect
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Cemu-PS5 by Press5elect"; see NOTICE.
//
// Crux2, from Cemu-PS5 (by Press5elect) - USB devices as the port's controller readers need them: the nodes that are there, and one opened
// node with its transfers. The console's bus is ugen_bus.cpp (FreeBSD's ugen nodes); the tests have made-up ones;
// a PC build has none. Nothing here knows what a device is (ps5_btpads.cpp does).
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ps5::usb
{
	struct Node
	{
		std::string path;
		// Another device under the same path has another one: a device is looked at once for as long as it is there.
		uint64_t identity = 0;
	};

	struct Identity
	{
		uint16_t vendor = 0, product = 0;
		uint8_t deviceClass = 0, subclass = 0, protocol = 0;
		std::string name;
	};

	// A transfer that ended.
	struct Ended
	{
		int channel = 0;
		bool ok = false;
		bool cancelled = false;
		uint32_t length = 0;
		int error = 0; // the bus's own number, for the log
	};

	// An opened node. One thread runs the channels; Control may be called from another one at the same time.
	// Destroying it ends what still runs and closes the node, in half a second at most.
	class Device
	{
	public:
		virtual ~Device() = default;
		virtual bool Identify(Identity& identity) = 0;
		// The active configuration's descriptors, all of them; empty when they could not be read.
		virtual std::vector<uint8_t> Configuration() = 0;

		// Channels: transfers on interrupt and bulk endpoints, each with one at a time; of several on one endpoint the first
		// that was submitted ends first. 0, or errno.
		virtual int Channels(int count) = 0;
		virtual int OpenChannel(int channel, uint8_t endpoint, uint32_t size) = 0;
		// The next transfer. A read's bytes are in Data(channel) once it ended; a write's are taken from there.
		// clearStall: the endpoint refused the one before.
		virtual int Submit(int channel, uint32_t length, bool clearStall) = 0;
		virtual uint8_t* Data(int channel) = 0;
		virtual void Cancel(int channel) = 0; // it ends soon, cancelled
		enum class Next : uint8_t { None, One, Gone };
		virtual Next Collect(Ended& ended) = 0;
		// Until a transfer ends, at most this long.
		virtual void Wait(int milliseconds) = 0;

		// A control request without data coming back. Waits for the device (as long as the system lets it: 5 s).
		virtual int Control(uint8_t requestType, uint8_t request, uint16_t value, uint16_t index, const uint8_t* data, uint16_t length) = 0;
	};

	class Bus
	{
	public:
		virtual ~Bus() = default;
		// False when the nodes could not be listed (errno). None at all is not a failure.
		virtual bool List(std::vector<Node>& nodes) = 0;
		virtual std::shared_ptr<Device> Open(const Node& node, int& error) = 0;
	};

	// The console's own Bluetooth chip, on every console seen so far. It is only opened by who asks for it by name.
	inline constexpr const char* kConsoleRadioNode = "/dev/ugen0.2";

	Bus* SystemBus(); // ugen_bus.cpp on the console; null in a PC build

	// An interface's first setting, from the configuration's descriptors (USB 2.0, 9.6).
	struct Endpoint
	{
		uint8_t address = 0, type = 0; // type: 2 bulk, 3 interrupt
		uint16_t size = 0;
		bool In() const { return (address & 0x80) != 0; }
	};
	struct Interface
	{
		uint8_t number = 0, interfaceClass = 0, subclass = 0, protocol = 0;
		std::vector<Endpoint> endpoints;
	};
	std::vector<Interface> Interfaces(const std::vector<uint8_t>& configuration);

	// A device that no longer exists, among the errors of an open node's calls.
	bool MeansGone(int error);

	// The boot log and the thread's name and place; both may stay unset (the tests).
	void SetHooks(void (*log)(const char* line), void (*thread)(const char* name));
	void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));
	void NameThread(const char* name);
}
