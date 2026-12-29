// Crux2 - a Bluetooth host for the DualShock 3. See ds3_host.h.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// HCI commands and events: Core Specification, Vol 4 Part E, 7.1 (link control), 7.3 (baseband), 7.4
// (informational), 7.7 (events). L2CAP: Vol 3 Part A, 3.1 (the header) and 4 (signalling). Every length is
// checked before it is used.

#include "ds3_host.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace ps5::bluetooth
{
	namespace
	{
		enum : uint16_t
		{
			kDisconnect = 0x0406,
			kAccept = 0x0409,
			kReject = 0x040A,
			kKeyNegative = 0x040C,
			kPinReply = 0x040D,
			kReset = 0x0C03,
			kScanEnable = 0x0C1A,
			kSupervision = 0x0C37,
			kReadVersion = 0x1001,
			kReadBuffers = 0x1005,
			kReadAddress = 0x1009,
			// Realtek's own
			kRealtekLoad = 0xFC20,
			kRealtekCut = 0xFC6D,
		};
		constexpr uint16_t kControlPsm = 0x11, kInterruptPsm = 0x13; // the HID profile's two
		constexpr uint8_t kSetOutput = 0x52, kSetFeature = 0x53, kInput = 0xA1; // HID's first byte
		// The company numbers of other chips that hold no complete program of their own: MediaTek, Intel
		bool WantsProgram(uint16_t maker) { return maker == 0x0046 || maker == 0x0002; }

		uint16_t Get16(const uint8_t* d) { return static_cast<uint16_t>(d[0] | d[1] << 8); }
		void Put16(std::vector<uint8_t>& v, unsigned value)
		{
			v.push_back(static_cast<uint8_t>(value));
			v.push_back(static_cast<uint8_t>(value >> 8));
		}
		std::vector<uint8_t> Words(std::initializer_list<unsigned> values)
		{
			std::vector<uint8_t> v;
			for (const unsigned value : values)
				Put16(v, value);
			return v;
		}
		std::vector<uint8_t> With(const Address& address, std::initializer_list<uint8_t> more = {})
		{
			std::vector<uint8_t> v(address.begin(), address.end());
			v.insert(v.end(), more);
			return v;
		}
	} // namespace

	std::string Text(const Address& a)
	{
		char text[18];
		std::snprintf(text, sizeof(text), "..:%02x:%02x:%02x", a[2], a[1], a[0]);
		return text;
	}

	Ds3Host::Ds3Host(std::vector<Bond> bonds, Hooks hooks, int64_t now)
		: m_hooks(std::move(hooks))
		, m_bonds(std::move(bonds))
		, m_now(now)
	{
		Ask();
	}

	void Ds3Host::Ask()
	{
		Do(kReset);
		Do(kReadVersion);
		Do(kReadAddress);
		Do(kReadBuffers);
	}

	void Ds3Host::Say(const char* format, ...)
	{
		if (!m_hooks.log)
			return;
		char line[300];
		va_list args;
		va_start(args, format);
		std::vsnprintf(line, sizeof(line), format, args);
		va_end(args);
		m_hooks.log(line);
	}

	void Ds3Host::Do(uint16_t code, std::vector<uint8_t> parameters)
	{
		m_commands.push_back({code, std::move(parameters)});
	}

	Ds3Host::Link* Ds3Host::ByHandle(uint16_t handle)
	{
		for (Link& link : m_links)
			if (link.handle == handle && handle != 0xFFFF)
				return &link;
		return nullptr;
	}

	Ds3Host::Link* Ds3Host::ByAddress(const uint8_t* address)
	{
		for (Link& link : m_links)
			if (link.step != Step::Ending && std::memcmp(link.address.data(), address, 6) == 0)
				return &link;
		return nullptr;
	}

	bool Ds3Host::Welcome(const Address& address) const
	{
		return std::find(m_bonds.begin(), m_bonds.end(), Bond{address, m_host}) != m_bonds.end() &&
			   std::find(m_cabled.begin(), m_cabled.end(), address) == m_cabled.end();
	}

	void Ds3Host::SetBonds(std::vector<Bond> bonds, int64_t now)
	{
		m_bonds = std::move(bonds);
		for (Link& link : m_links)
			if (link.step != Step::Ending && !Welcome(link.address))
				Hang(link, now, "forgotten");
	}

	void Ds3Host::SetCabled(std::vector<Address> pads, int64_t now)
	{
		m_cabled = std::move(pads);
		for (Link& link : m_links)
			if (link.step != Step::Ending && !Welcome(link.address))
				Hang(link, now, "its cable is in: it is read there");
	}

	// ------------------------------------------------------------------ commands

	bool Ds3Host::Next(Packet& packet)
	{
		if (!m_commands.empty() && !m_running)
		{
			const Command command = std::move(m_commands.front());
			m_commands.pop_front();
			m_running = command.code;
			m_ranAt = m_now;
			packet.command = true;
			packet.bytes.clear();
			Put16(packet.bytes, command.code);
			packet.bytes.push_back(static_cast<uint8_t>(command.parameters.size()));
			packet.bytes.insert(packet.bytes.end(), command.parameters.begin(), command.parameters.end());
			return true;
		}
		int flying = 0;
		for (const Link& link : m_links)
			flying += link.flying;
		if (flying >= m_buffers)
			return false;
		for (Link& link : m_links)
		{
			if (link.out.empty() || link.handle == 0xFFFF || link.step == Step::Ending)
				continue;
			packet.command = false;
			packet.bytes = std::move(link.out.front());
			link.out.pop_front();
			++link.flying;
			link.flew = m_now;
			return true;
		}
		return false;
	}

	// A command was answered: by Command Complete, by Command Status, or (status 0xFF) not at all.
	void Ds3Host::Done(uint16_t code, uint8_t status, const uint8_t* data, size_t length, int64_t now)
	{
		switch (code)
		{
			case kReadVersion: // version, revision, LMP version, manufacturer, LMP subversion
				if (status == 0 && length >= 8)
				{
					m_manufacturer = Get16(data + 4);
					m_hci = data[0];
					m_revision = Get16(data + 1);
					m_subversion = Get16(data + 6);
					Say("bluetooth: the adapter's maker is %u, HCI version %u, revision %04x, LMP subversion %04x", m_manufacturer,
						m_hci, m_revision, m_subversion);
				}
				break;
			case kReadAddress:
				if (status == 0 && length >= 6)
					std::memcpy(m_host.data(), data, 6);
				else if (m_state == State::Starting && ++m_startStep < 4)
					m_commands.push_front({kReadAddress, {}});
				break;
			case kReadBuffers: // ACL length, SCO length, ACL packets, SCO packets
				if (status == 0 && length >= 7)
					m_buffers = std::clamp<int>(Get16(data + 3), 1, 6);
				if (m_state == State::Starting && !m_closing)
					Start();
				break;
			case kRealtekCut:
				if (m_state != State::Starting)
					break;
				if (status != 0 || length < 1)
				{
					NotTaken("the chip does not say which cut it is");
					break;
				}
				m_cut = data[0];
				m_state = State::WantsFirmware;
				Say("bluetooth: a Realtek %s, cut %u: it needs its firmware (%s)", m_chip->name, m_cut, m_chip->firmware.name);
				break;
			case kRealtekLoad:
				if (m_state != State::Loading)
					break;
				if (status != 0)
					NotTaken(status == 0xFF ? "no answer to piece " + std::to_string(m_piece) :
											  "piece " + std::to_string(m_piece) + " was refused, status " + std::to_string(status));
				else if (!m_lastPiece)
				{
					++m_piece;
					LoadPiece();
				}
				else
				{
					m_loaded = true;
					Say("bluetooth: the firmware is loaded: %zu bytes in %d ms", m_program.size(), static_cast<int>(now - m_loadedAt));
					m_program = {};
					m_state = State::Starting;
					m_startStep = 0;
					Ask(); // it is another controller now
				}
				break;
			case kReset:
				if (status != 0)
					Say("bluetooth: the adapter did not take the reset (0x%02x)", status);
				break;
			default:
				break;
		}
	}

	bool Ds3Host::Firmware()
	{
		if (m_manufacturer != realtek::kMaker)
			return false;
		m_chip = realtek::Find(m_subversion, m_revision, m_hci);
		if (m_chip && !m_loaded)
		{
			Do(kRealtekCut);
			return true;
		}
		if (m_chip)
		{
			NotTaken("the chip still runs its ROM");
			return true;
		}
		if (realtek::IsRom(m_subversion))
		{
			m_state = State::NeedsFirmware;
			Say("bluetooth: this adapter has a Realtek chip there is no firmware for here (%04x, revision %04x)", m_subversion, m_revision);
			return true;
		}
		if (!m_loaded)
			Say("bluetooth: a Realtek chip that has its firmware from an earlier start (%04x%04x)", m_revision, m_subversion);
		return false;
	}

	void Ds3Host::NotTaken(const std::string& why)
	{
		m_commands.clear();
		m_program = {};
		m_state = State::Silent;
		Say("bluetooth: the adapter's firmware could not be loaded: %s", why.c_str());
	}

	void Ds3Host::Load(const std::vector<uint8_t>& firmware, const std::vector<uint8_t>& configuration, int64_t now)
	{
		m_now = now;
		if (m_state != State::WantsFirmware || m_closing)
			return;
		std::string why;
		m_program = realtek::Program(*m_chip, m_cut, firmware, configuration, why);
		if (m_program.empty())
		{
			NotTaken(why);
			return;
		}
		m_state = State::Loading;
		m_loadedAt = now;
		m_piece = 0;
		LoadPiece();
	}

	void Ds3Host::LoadPiece() { Do(kRealtekLoad, realtek::Piece(m_program, m_piece, m_lastPiece)); }

	void Ds3Host::Start()
	{
		if (Firmware())
			return;
		if (m_host == Address{})
		{
			m_state = State::Silent;
			Say("bluetooth: the adapter does not answer");
			return;
		}
		if (WantsProgram(m_manufacturer))
		{
			m_state = State::NeedsFirmware;
			Say("bluetooth: this adapter works only after a program is loaded into it (maker %u), which Crux2 does not have", m_manufacturer);
			return;
		}
		Do(kScanEnable, {2}); // it can be called; it is not to be found
		m_state = State::Ready;
		const auto known = std::count_if(m_bonds.begin(), m_bonds.end(), [&](const Bond& bond) { return bond.host == m_host; });
		Say("bluetooth: ready, address %s, %d data packets at a time, %d paired pads", Text(m_host).c_str(), m_buffers, static_cast<int>(known));
	}

	// ------------------------------------------------------------------ events

	void Ds3Host::Event(const uint8_t* e, size_t length, int64_t now)
	{
		m_now = now;
		if (length < 2 || length != 2u + e[1])
			return;
		const uint8_t* d = e + 2;
		const size_t n = e[1];
		switch (e[0])
		{
			case 0x03: // Connection Complete: status, handle, address, type, encryption
			{
				if (n != 11)
					return;
				Link* link = ByAddress(d + 3);
				if (!link || link->step != Step::Answering || d[9] != 1)
				{
					if (d[0] == 0 && d[9] == 1) // its call was given up here in the meantime
						Do(kDisconnect, {d[1], d[2], 0x13});
					return;
				}
				if (d[0] != 0)
				{
					Say("bluetooth: %s could not be connected (0x%02x)", Text(link->address).c_str(), d[0]);
					Remove(*link, "not connected");
					return;
				}
				link->handle = Get16(d + 1) & 0x0FFF;
				link->step = Step::Opening;
				link->since = link->acted = now;
				Say("bluetooth: %s connected", Text(link->address).c_str());
				Do(kSupervision, {d[1], d[2], 0x40, 0x1F}); // 5 s without a sign end the link
				return;
			}
			case 0x04: // Connection Request: address, class, type
			{
				if (n != 10)
					return;
				Address address;
				std::memcpy(address.data(), d, 6);
				if (d[9] == 1 && m_state == State::Ready && !m_closing && Welcome(address))
				{
					if (Link* link = ByAddress(d)) // it calls anew: the old link is over
					{
						if (link->step == Step::Answering)
							return;
						Remove(*link, "it called again");
					}
					if (std::count_if(m_links.begin(), m_links.end(), [](const Link& link) { return link.step != Step::Ending; }) <
						static_cast<std::ptrdiff_t>(kPads))
					{
						Link& link = m_links.emplace_back();
						link.address = address;
						link.since = link.acted = now;
						Do(kAccept, With(address, {0x00})); // and be the one who sets the pace: there can be four
						return;
					}
				}
				if (++m_refused <= 8) // (one that is not wanted calls again and again)
					Say("bluetooth: a call of %s (class %02x%02x%02x) was refused: %s", Text(address).c_str(), d[8], d[7], d[6],
						std::find(m_cabled.begin(), m_cabled.end(), address) != m_cabled.end() ? "its cable is in" :
						Welcome(address)                                                       ? "no place is free" :
																								 "it was not paired here");
				Do(kReject, With(address, {0x0F}));
				return;
			}
			case 0x05: // Disconnection Complete: status, handle, reason
			{
				if (n != 4 || d[0] != 0)
					return;
				if (Link* link = ByHandle(Get16(d + 1) & 0x0FFF))
				{
					Say("bluetooth: %s disconnected (0x%02x)", Text(link->address).c_str(), d[3]);
					Remove(*link, d[3] == 0x08 ? "out of reach" : "it was switched off");
				}
				return;
			}
			case 0x0E: // Command Complete: how many more, the command, its answer
			case 0x0F: // Command Status: status, how many more, the command
			{
				const bool complete = e[0] == 0x0E;
				if (complete ? n < 3 : n != 4)
					return;
				const uint16_t command = Get16(d + (complete ? 1 : 2));
				if (!m_running || command != m_running)
					return;
				m_running = 0;
				m_silent = 0;
				if (!complete)
					Done(command, d[0], nullptr, 0, now);
				else
					Done(command, n > 3 ? d[3] : 0, d + std::min<size_t>(n, 4), n > 4 ? n - 4 : 0, now);
				return;
			}
			case 0x13: // Number Of Completed Packets: for each handle how many
				if (n < 1 || n != 1 + d[0] * 4u)
					return;
				for (size_t i = 0; i < d[0]; ++i)
					if (Link* link = ByHandle(Get16(d + 1 + i * 4) & 0x0FFF))
						link->flying = std::max(0, link->flying - Get16(d + 3 + i * 4));
				return;
			case 0x16: // PIN Code Request: address
			case 0x17: // Link Key Request: address
			{
				if (n != 6)
					return;
				Link* link = ByAddress(d);
				if (!link)
					return;
				if (e[0] == 0x17)
				{
					Do(kKeyNegative, With(link->address)); // none is kept: it asks for the PIN then
					return;
				}
				std::vector<uint8_t> p = With(link->address, {4, '0', '0', '0', '0'});
				p.resize(6 + 1 + 16);
				Do(kPinReply, std::move(p));
				Say("bluetooth: %s asks for a PIN: 0000", Text(link->address).c_str());
				return;
			}
			default:
				return;
		}
	}

	// ------------------------------------------------------------------ a link: its channels

	void Ds3Host::Queue(Link& link, uint16_t channel, const uint8_t* data, size_t length)
	{
		if (link.handle == 0xFFFF)
			return;
		if (link.out.size() >= 32)
			link.out.pop_front();
		std::vector<uint8_t> packet;
		packet.reserve(8 + length);
		Put16(packet, link.handle | 0x2000); // the first piece, and the only one: these are short
		Put16(packet, static_cast<unsigned>(length + 4));
		Put16(packet, static_cast<unsigned>(length));
		Put16(packet, channel);
		packet.insert(packet.end(), data, data + length);
		link.out.push_back(std::move(packet));
	}

	void Ds3Host::Signal(Link& link, uint8_t code, uint8_t id, const std::vector<uint8_t>& data)
	{
		std::vector<uint8_t> frame{code, id};
		Put16(frame, static_cast<unsigned>(data.size()));
		frame.insert(frame.end(), data.begin(), data.end());
		Queue(link, 0x0001, frame.data(), frame.size());
	}

	void Ds3Host::AskFor(Link& link, uint8_t code, const std::vector<uint8_t>& data)
	{
		Signal(link, code, link.signal, data);
		link.signal = link.signal == 0xFF ? 1 : link.signal + 1;
	}

	uint16_t Ds3Host::NewChannel()
	{
		const uint16_t channel = m_nextChannel++;
		if (m_nextChannel < 0x0040)
			m_nextChannel = 0x0040;
		return channel;
	}

	// The pad opens both itself; what is still missing after a second is asked for, and asked for again.
	void Ds3Host::OpenChannels(Link& link, int64_t now)
	{
		if (now - link.acted < 1000)
			return;
		link.acted = now;
		for (Channel* channel : {&link.control, &link.interrupt})
		{
			if (channel->Open())
				continue;
			if (!channel->remote)
			{
				if (!channel->local)
					channel->local = NewChannel();
				AskFor(link, 0x02, Words({channel == &link.control ? kControlPsm : kInterruptPsm, channel->local}));
			}
			else if (!channel->ours)
				AskFor(link, 0x04, Words({channel->remote, 0}));
			break; // the second one after the first
		}
	}

	void Ds3Host::MaybeOpen(Link& link, int64_t now)
	{
		if (link.step != Step::Opening || !link.interrupt.Open() || !link.control.Open())
			return;
		link.step = Step::Waking;
		link.since = now;
		link.wakes = 0;
		Wake(link, now);
	}

	void Ds3Host::Wake(Link& link, int64_t now)
	{
		static constexpr uint8_t kReportsOn[] = {kSetFeature, 0xF4, 0x42, 0x03, 0x00, 0x00};
		link.acted = now;
		++link.wakes;
		Queue(link, link.control.remote, kReportsOn, sizeof(kReportsOn));
	}

	void Ds3Host::Signals(Link& link, const uint8_t* data, size_t length, int64_t now)
	{
		const auto channelOf = [&](uint16_t local) -> Channel* {
			for (Channel* channel : {&link.control, &link.interrupt})
				if (local && channel->local == local)
					return channel;
			return nullptr;
		};
		while (length >= 4 && link.step != Step::Ending)
		{
			const uint8_t code = data[0], id = data[1];
			const size_t n = Get16(data + 2);
			const uint8_t* d = data + 4;
			if (n > length - 4)
				return;
			data += 4 + n;
			length -= 4 + n;
			switch (code)
			{
				case 0x02: // Connection Request: PSM, its channel
				{
					if (n < 4)
						break;
					const uint16_t psm = Get16(d), theirs = Get16(d + 2);
					Channel* channel = psm == kControlPsm ? &link.control : psm == kInterruptPsm ? &link.interrupt : nullptr;
					if (!channel || theirs < 0x40)
					{
						Signal(link, 0x03, id, Words({0, theirs, 2, 0})); // nothing here by that number
						break;
					}
					if (channel->remote != theirs)
					{
						const uint16_t local = channel->local && !channel->remote ? channel->local : NewChannel();
						*channel = {};
						channel->local = local;
						channel->remote = theirs;
					}
					Signal(link, 0x03, id, Words({channel->local, theirs, 0, 0}));
					if (!channel->ours)
					{
						AskFor(link, 0x04, Words({channel->remote, 0})); // no option: 672 bytes at most, more than any report
						link.acted = now;
					}
					break;
				}
				case 0x03: // Connection Response: its channel, ours, result, status
				{
					if (n < 8)
						break;
					Channel* channel = channelOf(Get16(d + 2));
					if (!channel || channel->remote)
						break;
					const uint16_t result = Get16(d + 4);
					if (result == 1) // it is thinking about it
						link.acted = now;
					else if (result == 0 && Get16(d) >= 0x40)
					{
						channel->remote = Get16(d);
						AskFor(link, 0x04, Words({channel->remote, 0}));
						link.acted = now;
					}
					else
						channel->local = 0; // refused: asked again, with another number
					break;
				}
				case 0x04: // Configuration Request: our channel, flags, options
				{
					if (n < 4)
						break;
					Channel* channel = channelOf(Get16(d));
					if (!channel || !channel->remote)
					{
						Signal(link, 0x01, id, Words({2, Get16(d), 0})); // no such channel
						break;
					}
					const unsigned more = Get16(d + 2) & 1;
					Signal(link, 0x05, id, Words({channel->remote, more, 0})); // whatever it wants: sizes and times of short reports
					if (!more)
						channel->theirs = true;
					MaybeOpen(link, now);
					break;
				}
				case 0x05: // Configuration Response: our channel, flags, result
				{
					if (n < 6)
						break;
					Channel* channel = channelOf(Get16(d));
					if (channel && Get16(d + 4) == 0)
						channel->ours = true;
					MaybeOpen(link, now);
					break;
				}
				case 0x06: // Disconnection Request: our channel, its
				{
					if (n < 4)
						break;
					Channel* channel = channelOf(Get16(d));
					if (!channel || channel->remote != Get16(d + 2))
						break;
					Signal(link, 0x07, id, {d[0], d[1], d[2], d[3]});
					*channel = {};
					if (link.step != Step::Opening)
						Hang(link, now, "it closed its channel");
					break;
				}
				case 0x08: // Echo Request
					Signal(link, 0x09, id, {});
					break;
				case 0x0A: // Information Request: not supported, whatever it is
					if (n >= 2)
						Signal(link, 0x0B, id, {d[0], d[1], 1, 0});
					break;
				case 0x01: // Command Reject
				case 0x07:
				case 0x09:
				case 0x0B:
					break;
				default:
					Signal(link, 0x01, id, {0, 0});
					break;
			}
		}
	}

	void Ds3Host::Frame(Link& link, uint16_t channel, const uint8_t* data, size_t length, int64_t now)
	{
		if (channel == 0x0001)
		{
			Signals(link, data, length, now);
			return;
		}
		if (channel == link.control.local && link.control.remote)
		{
			// The answers to what was set there: a handshake, its result in the low half.
			if (length && (data[0] & 0xF0) == 0 && link.outputWaits)
			{
				link.answers = true;
				link.outputWaits = false;
				if ((data[0] & 0x0F) != 1) // (1: not ready, it is asked again after a moment)
					link.outputTries = 0;
				Output(link, now);
			}
			return;
		}
		if (channel != link.interrupt.local || !link.interrupt.remote)
			return;
		// A HID input and the report: 01, then 48 bytes. One whose second byte is ff and the rest 0 comes now
		// and then by Bluetooth, and is none (Linux's hid-sony.c leaves it out as well).
		if (length < 1 + 49 || data[0] != kInput || data[1] != 0x01 || data[2] == 0xFF)
			return;
		if (link.step == Step::Waking)
		{
			link.step = Step::Up;
			link.since = now;
			Say("bluetooth: the DualShock 3 %s is ready", Text(link.address).c_str());
			if (m_hooks.came)
				m_hooks.came(link.address);
		}
		if (link.step == Step::Up && m_hooks.report)
			m_hooks.report(link.address, data + 1, 49);
	}

	void Ds3Host::Data(const uint8_t* data, size_t length, int64_t now)
	{
		m_now = now;
		if (length < 4 || length != 4u + Get16(data + 2))
			return;
		Link* link = ByHandle(Get16(data) & 0x0FFF);
		if (!link || link->step == Step::Ending)
			return;
		const int piece = data[1] >> 4 & 3;
		data += 4;
		length -= 4;
		if (piece != 1) // the first
			link->part.assign(data, data + length);
		else if (link->part.empty())
			return;
		else
			link->part.insert(link->part.end(), data, data + length);
		if (link->part.size() < 4)
			return;
		const size_t whole = 4u + Get16(link->part.data());
		if (whole > 4 + 1024 || link->part.size() > whole)
		{
			link->part.clear();
			return;
		}
		if (link->part.size() < whole)
			return;
		const std::vector<uint8_t> frame = std::move(link->part);
		link->part.clear();
		Frame(*link, Get16(frame.data() + 2), frame.data() + 4, frame.size() - 4, now);
	}

	bool Ds3Host::Send(const Address& pad, const uint8_t* report, size_t length)
	{
		Link* link = ByAddress(pad.data());
		if (!link || link->step != Step::Up || !length || length > 64)
			return false;
		link->output.assign(1, kSetOutput);
		link->output.insert(link->output.end(), report, report + length);
		link->outputNew = true;
		link->outputTries = 0;
		Output(*link, m_now);
		return true;
	}

	void Ds3Host::Output(Link& link, int64_t now)
	{
		constexpr int TRIES = 3;
		constexpr int64_t ANSWER_MS = 300, MOMENT_MS = 30;
		if (link.step != Step::Up)
			return;
		if (link.outputWaits)
		{
			if (now - link.outputAt < (link.answers ? ANSWER_MS : MOMENT_MS))
				return;
			link.outputWaits = false;
			if (!link.answers || link.outputTries >= TRIES)
			{
				link.answers = false;
				link.outputTries = 0;
			}
		}
		if (!link.outputNew && (!link.outputTries || link.outputTries >= TRIES || now - link.outputAt < MOMENT_MS))
			return;
		link.outputTries = link.outputNew ? 1 : link.outputTries + 1;
		link.outputNew = false;
		link.outputWaits = true;
		link.outputAt = now;
		Queue(link, link.control.remote, link.output.data(), link.output.size());
	}

	// ------------------------------------------------------------------ the end of a link

	void Ds3Host::Hang(Link& link, int64_t now, const char* why)
	{
		if (link.step == Step::Ending)
			return;
		if (link.step == Step::Answering) // (its connection is not made yet: refused when it is)
		{
			Remove(link, why);
			return;
		}
		Say("bluetooth: %s is let go (%s)", Text(link.address).c_str(), why);
		if (link.step == Step::Up && m_hooks.left)
			m_hooks.left(link.address, why);
		link.step = Step::Ending;
		link.since = now;
		link.out.clear();
		Do(kDisconnect, {static_cast<uint8_t>(link.handle), static_cast<uint8_t>(link.handle >> 8), 0x13}); // the user's wish
	}

	// Over, without a word to it. The link itself goes with the next Tick: callers may still hold it.
	void Ds3Host::Remove(Link& link, const char* why)
	{
		if (link.step == Step::Up && m_hooks.left)
			m_hooks.left(link.address, why);
		link.step = Step::Ending;
		link.handle = 0xFFFF;
		link.out.clear();
	}

	void Ds3Host::Close(int64_t now)
	{
		m_now = now;
		if (m_closing || m_state == State::Closed)
			return;
		m_closing = std::max<int64_t>(now, 1);
		m_commands.clear(); // what has not been sent yet is not needed any more
		for (Link& link : m_links)
			Hang(link, now, "Crux2 stops using it");
		if (m_state == State::Ready)
			Do(kScanEnable, {0});
	}

	// ------------------------------------------------------------------ time

	void Ds3Host::Tick(int64_t now)
	{
		m_now = now;
		if (m_running && now - m_ranAt > (m_running == kRealtekLoad ? 10000 : m_running == kReset ? 3000 : 1000))
		{
			const uint16_t code = m_running;
			m_running = 0;
			if (++m_silent >= 6 && m_state == State::Starting)
			{
				m_commands.clear();
				m_state = State::Silent;
				Say("bluetooth: the adapter does not answer (%04x)", code);
			}
			else
				Done(code, 0xFF, nullptr, 0, now);
		}
		for (Link& link : m_links)
		{
			const int64_t in = now - link.since;
			if (link.flying && now - link.flew > 1000) // the news of their arrival was lost
				link.flying = 0;
			switch (link.step)
			{
				case Step::Answering:
					if (in > 6000)
						Remove(link, "its call was over");
					break;
				case Step::Opening:
					if (in > 8000)
						Hang(link, now, "its channels did not open");
					else
						OpenChannels(link, now);
					break;
				case Step::Waking:
					if (now - link.acted < 1000)
						break;
					if (link.wakes < 5)
						Wake(link, now);
					else
						Hang(link, now, "it sent no reports");
					break;
				case Step::Up:
					Output(link, now);
					break;
				case Step::Ending:
					if (in > 2000)
						link.handle = 0xFFFF;
					break;
			}
		}
		std::erase_if(m_links, [](const Link& link) { return link.step == Step::Ending && link.handle == 0xFFFF; });
		if (m_closing && ((m_links.empty() && m_commands.empty() && !m_running) || now - m_closing > 500))
			m_state = State::Closed;
	}
} // namespace ps5::bluetooth
