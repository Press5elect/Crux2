// Crux2 - a Bluetooth host that knows one kind of device, the DualShock 3 (and the SIXAXIS).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// Only the protocol: bytes of the controller go in (Event, Data), bytes for it come out (Next), and the
// time is handed to it. No thread, no USB, no file. Made from Cemu-PS5's host for Wii Remotes (by
// Press5elect, GPL-3.0-or-later), whose HCI and L2CAP code this is, for a USB adapter that is nobody else's.
//
// A DualShock 3 is not searched for and has no pairing of Bluetooth's kind. Over its cable it is told one
// host's address (feature report 0xF5; ps5_btpads.cpp does that). From then on the PS button makes it
// call that address; it opens the HID profile's two channels itself and proves nothing, so only pads
// that were given our address by us (the bonds) are let in. Some copies of it do ask for a PIN: 0000.
// Then it is silent until SET_REPORT feature 0xF4 {42 03 00 00} on the control channel, as over Linux.

#pragma once

#include "realtek.h"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace ps5::bluetooth
{
	using Address = std::array<uint8_t, 6>; // as HCI sends it: the last byte of the written address first
	std::string Text(const Address& address); // its last three bytes only: logs are passed on

	struct Bond
	{
		Address pad{};
		Address host{}; // the adapter it calls
		bool operator==(const Bond&) const = default;
	};

	class Ds3Host
	{
	public:
		static constexpr size_t kPads = 4;
		enum class State : uint8_t
		{
			Starting,
			Ready,
			WantsFirmware, // Chip() says which: Load it
			Loading,
			NeedsFirmware, // of a kind that is not known here
			Silent, // no answer, or the firmware was not taken
			Closed,
		};
		struct Packet
		{
			bool command = false; // else ACL data
			std::vector<uint8_t> bytes;
		};
		struct Hooks
		{
			std::function<void(const Address&)> came; // with its first report
			std::function<void(const Address&, const char* why)> left;
			std::function<void(const Address&, const uint8_t* report, size_t length)> report; // its id first
			std::function<void(const std::string&)> log;
		};

		Ds3Host(std::vector<Bond> bonds, Hooks hooks, int64_t now);

		void Event(const uint8_t* data, size_t length, int64_t now);
		void Data(const uint8_t* data, size_t length, int64_t now);
		void Tick(int64_t now);
		bool Next(Packet& packet); // in order; Tick before it

		void Load(const std::vector<uint8_t>& firmware, const std::vector<uint8_t>& configuration, int64_t now);
		void SetBonds(std::vector<Bond> bonds, int64_t now); // one that is connected and not in it is hung up on
		/// Pads whose cable is in: they are read there, and not let in here.
		void SetCabled(std::vector<Address> pads, int64_t now);
		/// An output report, its id first, by SET_REPORT on the control channel (as Linux sends it).
		bool Send(const Address& pad, const uint8_t* report, size_t length);
		void Close(int64_t now); // ends the links (the pads switch off); Closed in half a second at most

		State Now() const { return m_state; }
		const realtek::Chip* Chip() const { return m_chip; }
		const Address& Host() const { return m_host; }
		bool AnyLink() const { return !m_links.empty(); }

	private:
		struct Channel
		{
			uint16_t local = 0, remote = 0; // 0: not yet
			bool ours = false, theirs = false; // each side's configuration was accepted
			bool Open() const { return remote && ours && theirs; }
		};
		enum class Step : uint8_t { Answering, Opening, Waking, Up, Ending };
		struct Link
		{
			Address address{};
			uint16_t handle = 0xFFFF;
			Step step = Step::Answering;
			Channel control, interrupt;
			int64_t since = 0; // the step's begin
			int64_t acted = 0; // the last thing done for it
			int wakes = 0;
			std::vector<uint8_t> part; // an L2CAP packet that has not come whole
			std::deque<std::vector<uint8_t>> out;
			int flying = 0;
			int64_t flew = 0;
			uint8_t signal = 1;
			// The output report the pad should have: one at a time, the next (always the newest) when the pad has
			// answered. Two in a row and it may take only the first: a "stop" lost so leaves the motors running.
			std::vector<uint8_t> output;
			int outputTries = 0; // of this one; 0: it has it
			bool outputWaits = false; // for the pad's answer
			bool outputNew = false; // not sent yet
			bool answers = true; // (a copy that never does is given a moment instead)
			int64_t outputAt = 0;
		};
		struct Command
		{
			uint16_t code;
			std::vector<uint8_t> parameters;
		};

		void Say(const char* format, ...) __attribute__((format(printf, 2, 3)));
		void Do(uint16_t code, std::vector<uint8_t> parameters = {});
		void Done(uint16_t code, uint8_t status, const uint8_t* data, size_t length, int64_t now);
		void Ask();
		void Start();
		bool Firmware(); // whether the start waits for one
		void NotTaken(const std::string& why);
		void LoadPiece();
		bool Welcome(const Address& address) const;
		void OpenChannels(Link& link, int64_t now);
		void MaybeOpen(Link& link, int64_t now);
		void Wake(Link& link, int64_t now);
		void Hang(Link& link, int64_t now, const char* why);
		void Remove(Link& link, const char* why);
		void Signal(Link& link, uint8_t code, uint8_t id, const std::vector<uint8_t>& data);
		void AskFor(Link& link, uint8_t code, const std::vector<uint8_t>& data);
		void Signals(Link& link, const uint8_t* data, size_t length, int64_t now);
		void Frame(Link& link, uint16_t channel, const uint8_t* data, size_t length, int64_t now);
		void Output(Link& link, int64_t now);
		void Queue(Link& link, uint16_t channel, const uint8_t* data, size_t length);
		uint16_t NewChannel();
		Link* ByHandle(uint16_t handle);
		Link* ByAddress(const uint8_t* address);

		Hooks m_hooks;
		std::vector<Bond> m_bonds;
		std::vector<Address> m_cabled;
		State m_state = State::Starting;
		int64_t m_now = 0;
		Address m_host{};
		uint16_t m_manufacturer = 0xFFFF;
		int m_buffers = 2;

		std::deque<Command> m_commands;
		uint16_t m_running = 0; // the command whose answer is waited for
		int64_t m_ranAt = 0;
		int m_silent = 0; // commands without an answer in a row
		int m_startStep = 0;

		uint8_t m_hci = 0, m_cut = 0;
		uint16_t m_revision = 0, m_subversion = 0;
		const realtek::Chip* m_chip = nullptr;
		std::vector<uint8_t> m_program;
		size_t m_piece = 0;
		bool m_lastPiece = false, m_loaded = false;
		int64_t m_loadedAt = 0;

		std::deque<Link> m_links; // references stay good while others are added
		uint16_t m_nextChannel = 0x0040;
		int64_t m_closing = 0;
		unsigned m_refused = 0;
	};
} // namespace ps5::bluetooth
