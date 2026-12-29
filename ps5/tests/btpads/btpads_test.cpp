// Crux2 - DualShock 3 pads by Bluetooth, tried on the PC: a made-up USB adapter (HCI), made-up pads
// (L2CAP and HID as a DualShock 3 speaks them) and a made-up cable, under the real threads.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The adapter's and the bus's make-up is after Cemu-PS5's tests (by Press5elect, GPL-3.0-or-later).

#include "ps5_btpads.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>

using namespace ps5::usb;
using Bytes = std::vector<uint8_t>;
using ps5::bluetooth::Address;
using PS5BtPads::FirmwareAnswer;
using PS5BtPads::Radio;

static int s_failed = 0, s_checked = 0;
static void Check(bool ok, const char* what)
{
	s_checked++;
	if (!ok)
	{
		s_failed++;
		std::printf("FAILED: %s\n", what);
	}
}
static int64_t Now()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
template <typename F>
static bool Wait(F&& done, int ms = 4000)
{
	for (const int64_t end = Now() + ms; Now() < end; std::this_thread::sleep_for(std::chrono::milliseconds(2)))
		if (done())
			return true;
	return done();
}
static unsigned Le(const Bytes& b, size_t at) { return at + 1 < b.size() ? b[at] | b[at + 1] << 8 : 0; }
static void Put(Bytes& b, unsigned v)
{
	b.push_back(static_cast<uint8_t>(v));
	b.push_back(static_cast<uint8_t>(v >> 8));
}

struct FakePad
{
	Address address{};
	Address calls{}; // the host it was told over the cable
	bool clone_pin = false; // asks for a key, then for a PIN
	bool stubborn = false; // does not keep a new host
	bool deaf = false; // sends no reports, whatever it is asked
	int ignores = 0; // the first requests for reports it does not hear
	bool woken = false; // over its cable: asked for what starts its reports
	uint8_t cross = 0; // its pressure; not 0: pressed
	// its link
	uint16_t handle = 0;
	uint16_t theirs[2] = {}, ours[2] = {0x70, 0x71};
	bool configured[2] = {}, reports = false, proven = true;
	int64_t next = 0;
	int count = 0;
	std::vector<Bytes> outputs; // SET_REPORT output, from its id
	int64_t busy_until = 0; // (SLOW_MS after an output: one that comes before is not taken, nor answered)
	int slow_ms = 0;
	unsigned lost = 0;
	bool owes = false; // the answer to it
};

struct FakeAdapter
{
	Address address{0x66, 0x55, 0x44, 0x33, 0x22, 0x11};
	uint16_t maker = 0x000A, revision = 0, subversion = 0x1234;
	uint8_t hci = 6;
	bool mute = false;
	unsigned rejected = 0, accepted = 0, pins = 0, resets = 0, disconnects = 0, violations = 0;
	uint8_t scan = 0;
	Bytes firmware;
	std::deque<Bytes> events, data;
	std::vector<FakePad*> pads;
	std::multimap<int64_t, std::pair<uint8_t, Bytes>> later;
	uint16_t next_handle = 0x0B;

	void Event(uint8_t code, Bytes p)
	{
		p.insert(p.begin(), {code, static_cast<uint8_t>(p.size())});
		events.push_back(std::move(p));
	}
	FakePad* By(const Bytes& p)
	{
		for (FakePad* pad : pads)
			if (p.size() >= 6 && std::equal(p.begin(), p.begin() + 6, pad->address.begin()))
				return pad;
		return nullptr;
	}
	FakePad* ByHandle(unsigned h)
	{
		for (FakePad* pad : pads)
			if (pad->handle && pad->handle == (h & 0xFFF))
				return pad;
		return nullptr;
	}
	/// The PS button: it calls the host it knows.
	void Press(FakePad& pad)
	{
		if (pad.handle || pad.calls != address || !(scan & 2))
			return;
		Bytes e(pad.address.begin(), pad.address.end());
		e.insert(e.end(), {0x08, 0x05, 0x00, 1});
		Event(0x04, e);
	}
	void Drop(FakePad& pad, uint8_t reason)
	{
		if (!pad.handle)
			return;
		Event(0x05, {0, static_cast<uint8_t>(pad.handle), 0, reason});
		pad.handle = 0;
	}
	void Command(const Bytes& c)
	{
		if (mute)
			return;
		if (c.size() < 3 || c.size() != 3u + c[2])
		{
			violations++;
			return;
		}
		const Bytes p(c.begin() + 3, c.end());
		const auto status = [&] { Event(0x0F, {0, 1, c[0], c[1]}); };
		const auto complete = [&](Bytes more) {
			more.insert(more.begin(), {1, c[0], c[1]});
			Event(0x0E, more);
		};
		switch (Le(c, 0))
		{
			case 0x0C03:
				resets++;
				for (FakePad* pad : pads)
					pad->handle = 0;
				complete({0});
				break;
			case 0x1001:
			{
				Bytes r{0, hci};
				Put(r, revision);
				r.push_back(6);
				Put(r, maker);
				Put(r, subversion);
				complete(r);
				break;
			}
			case 0x1009:
			{
				Bytes r{0};
				r.insert(r.end(), address.begin(), address.end());
				complete(r);
				break;
			}
			case 0x1005: complete({0, 0x36, 0x01, 0x40, 8, 0, 8, 0}); break;
			case 0x0C1A: scan = p[0]; complete({0}); break;
			case 0x0C37: complete({0, p[0], p[1]}); break;
			case 0xFC6D: complete({0, 1}); break;
			case 0xFC20:
				firmware.insert(firmware.end(), p.begin() + 1, p.end());
				complete({0, p[0]});
				if (p[0] & 0x80)
					revision = 0xDFC6, subversion = 0xD922;
				break;
			case 0x0406:
				status();
				disconnects++;
				if (FakePad* pad = ByHandle(Le(p, 0)))
					Drop(*pad, 0x16);
				break;
			case 0x0409:
				status();
				if (FakePad* pad = By(p))
				{
					accepted++;
					if (p[6] != 0)
						violations++;
					pad->handle = next_handle++;
					pad->reports = false;
					pad->proven = !pad->clone_pin;
					for (int i = 0; i < 2; i++)
						pad->theirs[i] = 0, pad->configured[i] = false;
					Bytes e{0, static_cast<uint8_t>(pad->handle), 0};
					e.insert(e.end(), p.begin(), p.begin() + 6);
					e.insert(e.end(), {1, 0});
					Event(0x03, e);
					if (pad->clone_pin)
						Event(0x17, Bytes(p.begin(), p.begin() + 6));
					else
						Ask(*pad, 0);
				}
				break;
			case 0x040A: status(); rejected++; break;
			case 0x040C:
				complete({0});
				Event(0x16, p);
				break;
			case 0x040D:
				complete({0});
				if (FakePad* pad = By(p); pad && p.size() == 23 && p[6] == 4 && std::memcmp(&p[7], "0000", 4) == 0)
				{
					pins++;
					pad->proven = true;
					Ask(*pad, 0);
				}
				break;
			default:
				violations++;
				complete({1});
				break;
		}
	}
	void Send(FakePad& pad, uint16_t channel, const Bytes& body)
	{
		// In two pieces when it is long: ACL packets of a slow adapter.
		Bytes whole;
		Put(whole, static_cast<unsigned>(body.size()));
		Put(whole, channel);
		whole.insert(whole.end(), body.begin(), body.end());
		for (size_t at = 0; at < whole.size(); at += 27)
		{
			const size_t n = std::min<size_t>(27, whole.size() - at);
			Bytes p{static_cast<uint8_t>(pad.handle), static_cast<uint8_t>(at ? 0x10 : 0x20)};
			Put(p, static_cast<unsigned>(n));
			p.insert(p.end(), whole.begin() + static_cast<std::ptrdiff_t>(at), whole.begin() + static_cast<std::ptrdiff_t>(at + n));
			data.push_back(p);
		}
	}
	void Signal(FakePad& pad, uint8_t code, uint8_t id, std::initializer_list<unsigned> words)
	{
		Bytes f{code, id};
		Put(f, static_cast<unsigned>(words.size() * 2));
		for (const unsigned w : words)
			Put(f, w);
		Send(pad, 1, f);
	}
	void Ask(FakePad& pad, int which) { Signal(pad, 0x02, static_cast<uint8_t>(0x30 + which), {which ? 0x13u : 0x11u, pad.ours[which]}); }
	void Data(const Bytes& packet)
	{
		if (packet.size() < 8 || packet.size() != 4u + Le(packet, 2) || Le(packet, 2) != 4u + Le(packet, 4))
		{
			violations++;
			return;
		}
		Event(0x13, {1, packet[0], static_cast<uint8_t>(packet[1] & 0xF), 1, 0});
		FakePad* pad = ByHandle(Le(packet, 0));
		if (!pad)
			return;
		const Bytes b(packet.begin() + 8, packet.end());
		const unsigned channel = Le(packet, 6);
		if (channel == 1)
		{
			const Bytes d(b.begin() + 4, b.end());
			if (b[0] == 0x03)
			{
				for (int i = 0; i < 2; i++)
					if (Le(d, 2) == pad->ours[i] && Le(d, 4) == 0)
					{
						pad->theirs[i] = static_cast<uint16_t>(Le(d, 0));
						Signal(*pad, 0x04, static_cast<uint8_t>(0x40 + i), {pad->theirs[i], 0});
					}
			}
			else if (b[0] == 0x04)
			{
				for (int i = 0; i < 2; i++)
					if (Le(d, 0) == pad->ours[i])
					{
						Signal(*pad, 0x05, b[1], {pad->theirs[i], 0, 0});
						if (!pad->configured[i] && i == 0)
							Ask(*pad, 1);
						pad->configured[i] = true;
					}
			}
			else if (b[0] == 0x02)
				violations++; // it opens them itself
		}
		else if (channel == pad->ours[0]) // the control channel
		{
			static const Bytes on{0x53, 0xF4, 0x42, 0x03, 0x00, 0x00};
			if (b == on && !pad->deaf && pad->ignores-- <= 0)
				pad->reports = true;
			else if (b.size() >= 2 && b[0] == 0x52 && pad->slow_ms && Now() < pad->busy_until)
			{
				pad->lost++;
				return;
			}
			else if (b.size() >= 2 && b[0] == 0x52 && pad->slow_ms)
			{
				pad->busy_until = Now() + pad->slow_ms;
				pad->outputs.emplace_back(b.begin() + 1, b.end());
				pad->owes = true;
				return;
			}
			else if (b.size() >= 2 && b[0] == 0x52)
				pad->outputs.emplace_back(b.begin() + 1, b.end());
			else if (b != on)
				violations++;
			Send(*pad, pad->theirs[0], {0x00}); // the handshake
		}
		else
			violations++; // a DualShock 3 takes nothing on its interrupt channel
	}
	void Tick()
	{
		for (FakePad* pad : pads)
		{
			if (pad->handle && pad->owes && Now() >= pad->busy_until)
			{
				pad->owes = false;
				Send(*pad, pad->theirs[0], {0x00});
			}
			if (!pad->handle || !pad->configured[0] || !pad->configured[1] || !pad->reports || Now() < pad->next)
				continue;
			pad->next = Now() + 10;
			Bytes r(50);
			r[0] = 0xA1;
			r[1] = 0x01;
			if (++pad->count % 5 == 0)
				r[2] = 0xFF; // the one that is none
			else
			{
				r[1 + 3] = pad->cross ? 0x40 : 0;
				r[1 + 6] = r[1 + 7] = r[1 + 8] = r[1 + 9] = 128;
				r[1 + 24] = pad->cross;
			}
			Send(*pad, pad->theirs[1], r);
		}
	}
};

class FakeBus final : public Bus
{
public:
	struct Port
	{
		std::string path;
		Identity id;
		FakeAdapter* adapter = nullptr;
		uint64_t identity = 0;
		int error = 0;
		bool plugged = true;
		unsigned opened = 0;
	};
	std::mutex mutex;
	std::vector<std::shared_ptr<Port>> ports;
	uint64_t identity = 0;

	std::shared_ptr<Port> Plug(const char* path, uint16_t vendor, uint16_t product, FakeAdapter* adapter)
	{
		std::scoped_lock lock(mutex);
		auto port = std::make_shared<Port>();
		port->path = path;
		port->id.vendor = vendor;
		port->id.product = product;
		port->id.deviceClass = 0xE0, port->id.subclass = port->id.protocol = 1;
		port->adapter = adapter;
		port->identity = ++identity;
		ports.push_back(port);
		return port;
	}
	void Unplug(const std::shared_ptr<Port>& port)
	{
		std::scoped_lock lock(mutex);
		port->plugged = false;
		std::erase(ports, port);
	}
	bool List(std::vector<Node>& nodes) override
	{
		std::scoped_lock lock(mutex);
		for (const auto& port : ports)
			nodes.push_back({port->path, port->identity});
		return true;
	}
	std::shared_ptr<Device> Open(const Node& node, int& error) override
	{
		std::scoped_lock lock(mutex);
		for (const auto& port : ports)
			if (port->path == node.path)
			{
				port->opened++;
				error = port->error;
				return error ? nullptr : std::make_shared<Handle>(*this, port);
			}
		error = ENXIO;
		return nullptr;
	}

private:
	class Handle final : public Device
	{
	public:
		Handle(FakeBus& bus, std::shared_ptr<Port> port)
			: m_bus(bus)
			, m_port(std::move(port))
		{
		}
		bool Identify(Identity& id) override
		{
			id = m_port->id;
			return true;
		}
		Bytes Configuration() override
		{
			return {9, 2, 39, 0, 1, 1, 0, 0xE0, 50, 9, 4, 0, 0, 3, 0xE0, 1, 1, 0, 7, 5, 0x81, 3, 16, 0, 1, 7, 5, 0x03, 2, 64, 0, 1, 7, 5, 0x84, 2, 64,
				0, 1};
		}
		int Channels(int count) override
		{
			m_channels.resize(static_cast<size_t>(count));
			return 0;
		}
		int OpenChannel(int channel, uint8_t endpoint, uint32_t size) override
		{
			m_channels[static_cast<size_t>(channel)] = {endpoint, Bytes(size)};
			return 0;
		}
		int Submit(int channel, uint32_t length, bool) override
		{
			std::scoped_lock lock(m_bus.mutex);
			if (!m_port->plugged)
				return ENXIO;
			auto& c = m_channels[static_cast<size_t>(channel)];
			if (c.first == 0x81)
				m_event_reads.push_back(channel);
			else if (c.first == 0x84)
				m_data_reads.push_back(channel);
			else
			{
				m_port->adapter->Data(Bytes(c.second.begin(), c.second.begin() + length));
				m_ended.push_back({channel, true, false, length, 0});
			}
			return 0;
		}
		uint8_t* Data(int channel) override { return m_channels[static_cast<size_t>(channel)].second.data(); }
		void Cancel(int) override {}
		Next Collect(Ended& ended) override
		{
			std::scoped_lock lock(m_bus.mutex);
			if (!m_port->plugged)
				return Next::Gone;
			Pump();
			if (m_ended.empty())
				return Next::None;
			ended = m_ended.front();
			m_ended.pop_front();
			return Next::One;
		}
		void Wait(int milliseconds) override
		{
			for (int i = 0; i < milliseconds; i++)
			{
				{
					std::scoped_lock lock(m_bus.mutex);
					Pump();
					if (!m_ended.empty() || !m_port->plugged)
						return;
				}
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
		}
		int Control(uint8_t type, uint8_t request, uint16_t, uint16_t, const uint8_t* data, uint16_t length) override
		{
			std::scoped_lock lock(m_bus.mutex);
			if (!m_port->plugged)
				return ENXIO;
			if (type != 0x20 || request != 0)
				return EPIPE;
			m_port->adapter->Command(Bytes(data, data + length));
			return 0;
		}

	private:
		void Pump()
		{
			FakeAdapter& a = *m_port->adapter;
			a.Tick();
			for (auto [from, reads] : {std::pair{&a.events, &m_event_reads}, std::pair{&a.data, &m_data_reads}})
				while (!from->empty() && !reads->empty())
				{
					const int channel = reads->front();
					reads->pop_front();
					Bytes& e = from->front();
					const size_t n = std::min(e.size(), from == &a.events ? size_t(16) : size_t(1024));
					std::copy_n(e.begin(), n, m_channels[static_cast<size_t>(channel)].second.begin());
					m_ended.push_back({channel, true, false, static_cast<uint32_t>(n), 0});
					e.erase(e.begin(), e.begin() + static_cast<std::ptrdiff_t>(n));
					if (e.empty())
						from->pop_front();
				}
		}
		FakeBus& m_bus;
		std::shared_ptr<Port> m_port;
		std::vector<std::pair<uint8_t, Bytes>> m_channels;
		std::deque<int> m_event_reads, m_data_reads;
		std::deque<Ended> m_ended;
	};
};

/// The USB ports with pads on cables.
struct Cables
{
	std::mutex mutex;
	std::vector<FakePad*> pads;
	std::vector<int> open; // by handle: a node is opened once
	bool guitar = false;
	void Set(std::vector<FakePad*> now)
	{
		std::scoped_lock lock(mutex);
		pads = std::move(now);
	}
};
class CableTransport final : public PS5UsbPads::Transport
{
public:
	explicit CableTransport(Cables& cables)
		: m_cables(cables)
	{
	}
	bool Start() override { return true; }
	void Stop() override {}
	bool Enumerate(std::vector<PS5UsbPads::DeviceInfo>* out) override
	{
		std::scoped_lock lock(m_cables.mutex);
		out->clear();
		for (FakePad* pad : m_cables.pads)
		{
			PS5UsbPads::DeviceInfo d;
			d.id = 0x100 + pad->address[0];
			d.vendor = 0x054c, d.product = 0x0268, d.interface_class = 3;
			out->push_back(d);
		}
		if (m_cables.guitar)
		{
			PS5UsbPads::DeviceInfo d;
			d.id = 0x500;
			d.vendor = 0x045e, d.product = 0x028e, d.interface_class = 0xff, d.interface_subclass = 0x5d, d.interface_protocol = 1;
			out->push_back(d);
		}
		return true;
	}
	int Open(const PS5UsbPads::DeviceInfo& d) override
	{
		// As the console's transport numbers what came through the ugen nodes: with bit 30 on top.
		const int handle = static_cast<int>(d.id & 0xff) | 0x40000000;
		std::scoped_lock lock(m_cables.mutex);
		if (std::count(m_cables.open.begin(), m_cables.open.end(), handle))
			return -1;
		m_cables.open.push_back(handle);
		return handle;
	}
	int Read(int handle, uint8_t* buffer, uint32_t size, uint32_t ms) override
	{
		if (ms)
			std::this_thread::sleep_for(std::chrono::milliseconds(ms));
		std::scoped_lock lock(m_cables.mutex);
		FakePad* pad = By(handle);
		if (!pad)
			return handle & 0xff ? -1 : 0;
		if (!pad->woken || size < 49)
			return 0;
		std::memset(buffer, 0, 49);
		buffer[0] = 0x01;
		buffer[3] = pad->cross ? 0x40 : 0;
		buffer[6] = buffer[7] = buffer[8] = buffer[9] = 128;
		buffer[24] = pad->cross;
		return 49;
	}
	bool Write(int, const uint8_t*, uint32_t) override { return true; }
	int Control(int handle, uint8_t type, uint8_t request, uint16_t value, uint16_t, uint8_t* data, uint16_t length) override
	{
		std::scoped_lock lock(m_cables.mutex);
		FakePad* pad = By(handle);
		if (!pad)
			return -1;
		if (type == 0xa1 && request == 1 && value == 0x03f2)
		{
			std::memset(data, 0, length);
			pad->woken = true;
			data[0] = 0xf2, data[1] = 0xff, data[3] = 0;
			std::reverse_copy(pad->address.begin(), pad->address.end(), data + 4);
			return 17;
		}
		if (type == 0xa1 && request == 1 && value == 0x03f5)
		{
			data[0] = 0x01, data[1] = 0;
			std::reverse_copy(pad->calls.begin(), pad->calls.end(), data + 2);
			return 8;
		}
		if (type == 0x21 && request == 9 && value == 0x03f5 && length == 8 && data[0] == 1 && !pad->stubborn)
			std::reverse_copy(data + 2, data + 8, pad->calls.begin());
		return length;
	}
	void Close(int handle) override
	{
		std::scoped_lock lock(m_cables.mutex);
		std::erase(m_cables.open, handle);
	}

private:
	FakePad* By(int handle)
	{
		for (FakePad* pad : m_cables.pads)
			if (pad->address[0] == (handle & ~0x40000000) && (handle & 0x40000000))
				return pad;
		return nullptr;
	}
	Cables& m_cables;
};

/// A firmware file with programs for the cuts 0 and 1, the second of 1000 bytes (see realtek.h).
static Bytes Firmware()
{
	Bytes f{'R', 'e', 'a', 'l', 't', 'e', 'c', 'h', 0x22, 0xD9, 0xC6, 0xDF, 2, 0, 1, 0, 2, 0, 64, 0, 0xE8, 0x03, 48, 0, 0, 0, 112, 0, 0, 0};
	f.resize(48, 0);
	f.insert(f.end(), 64, 0xEE);
	for (int i = 0; i < 1000; i++)
		f.push_back(static_cast<uint8_t>(i * 7));
	f.insert(f.end(), {14, 1, 0, 0x51, 0x04, 0xFD, 0x77}); // the project, read backwards
	return f;
}

struct Stage
{
	FakeBus bus;
	FakeAdapter adapter;
	Cables cables;
	std::mutex mutex;
	std::string file;
	std::vector<std::string> told;
	std::atomic<int> firmware_asked{0};
	std::atomic<FirmwareAnswer> answer{FirmwareAnswer::Coming};
	std::unique_ptr<PS5UsbPads::Manager> manager;

	explicit Stage(bool console_there = true)
	{
		if (console_there)
			bus.Plug(kConsoleRadioNode, 0x0E8D, 0x3603, nullptr);
	}
	void Start(bool all_usb = false)
	{
		PS5BtPads::Services s;
		s.bus = &bus;
		s.look_ms = 20;
		s.load = [this] {
			std::scoped_lock lock(mutex);
			return file;
		};
		s.save = [this](const std::string& text) {
			std::scoped_lock lock(mutex);
			file = text;
			return true;
		};
		s.tell = [this](const std::string& text) {
			std::scoped_lock lock(mutex);
			told.push_back(text);
		};
		s.firmware = [this](const auto&, Bytes& firmware, Bytes& configuration) {
			firmware_asked++;
			if (answer == FirmwareAnswer::Here)
				firmware = Firmware(), configuration = {0x55, 0xAB, 0x23, 0x87, 0, 0};
			return answer.load();
		};
		manager = std::make_unique<PS5UsbPads::Manager>();
		Check(manager->Start(PS5BtPads::WithBluetooth(std::make_unique<CableTransport>(cables), std::move(s), all_usb)), "it starts");
	}
	void Stop()
	{
		manager->Stop();
		manager.reset();
	}
	bool RadioIs(Radio r, int ms = 4000)
	{
		return Wait([&] { return PS5BtPads::GetStatus().radio == r; }, ms);
	}
	bool Told(const char* part, int ms = 4000)
	{
		return Wait([&] {
			std::scoped_lock lock(mutex);
			return std::any_of(told.begin(), told.end(), [&](const std::string& t) { return t.find(part) != std::string::npos; });
		}, ms);
	}
	bool Connected(size_t n, int ms = 6000)
	{
		return Wait([&] { return PS5BtPads::GetStatus().connected == n; }, ms);
	}
	void Press(FakePad& pad)
	{
		std::scoped_lock lock(bus.mutex);
		adapter.Press(pad);
	}
	template <typename F>
	auto With(F&& f)
	{
		std::scoped_lock lock(bus.mutex);
		return f();
	}
	void Pair(FakePad& pad)
	{
		cables.Set({&pad});
		PS5BtPads::StartPairing();
		Check(Wait([&] { std::scoped_lock lock(cables.mutex); return pad.calls == adapter.address; }), "the pad is told the adapter's address");
		Check(Told("paired. Unplug"), "and the player that it is paired");
		cables.Set({});
		Wait([&] { return !PS5BtPads::GetStatus().pairing; });
		std::this_thread::sleep_for(std::chrono::milliseconds(1300)); // the cable is out: seen at the next look
	}
};

static void PairAndPlay()
{
	Stage s;
	FakePad a, b, stranger;
	a.address = {1, 2, 3, 4, 5, 6};
	b.address = {2, 2, 3, 4, 5, 6};
	stranger.address = {3, 2, 3, 4, 5, 6};
	b.clone_pin = true;
	b.ignores = 2;
	stranger.calls = s.adapter.address; // told by another program once
	s.adapter.pads = {&a, &b, &stranger};
	const auto console = s.bus.ports.front();
	const auto port = s.bus.Plug("/dev/ugen1.3", 0x0A12, 0x0001, &s.adapter);
	s.cables.guitar = true;
	s.Start();
	Check(s.RadioIs(Radio::Ready), "a plain adapter gets ready");
	Check(s.With([&] { return s.adapter.scan; }) == 2, "it can be called, and not be found");
	Check(PS5BtPads::GetStatus().adapter == "0a12:0001" && PS5BtPads::GetStatus().paired == 0, "its status");

	s.Press(stranger);
	Check(Wait([&] { return s.With([&] { return s.adapter.rejected == 1; }); }), "a pad that was not paired here is refused");

	s.Pair(a);
	Check(PS5BtPads::GetStatus().paired == 1, "one is paired");
	{
		std::scoped_lock lock(s.mutex);
		Check(s.file == "060504030201 112233445566\n", "both addresses are kept");
	}
	s.With([&] { a.cross = 200; });
	s.Press(a);
	Check(s.Connected(1), "it connects by its PS button");
	Check(Wait([&] {
		const auto slot = s.manager->Get(0);
		return slot.connected && slot.state.buttons == (1u << PS5UsbPadLogic::SDL_SOUTH) && slot.state.pressure[PS5UsbPadLogic::SDL_SOUTH] > 0.78f;
	}), "Cross and its pressure arrive");
	Check(!s.manager->Get(1).connected, "with USB controllers off, another USB pad is not taken");
	bool steady = true;
	for (int i = 0; i < 200; i++)
	{
		steady = steady && s.manager->Get(0).state.buttons == (1u << PS5UsbPadLogic::SDL_SOUTH);
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	Check(steady, "the reports that are none are left out");
	Check(Wait([&] { return s.With([&] { return !a.outputs.empty() && a.outputs.back().size() == 36 && a.outputs.back()[0] == 1 && a.outputs.back()[10] == 2; }); }),
		"the light of player 1");
	s.manager->SetRumble(0, 180, 1);
	Check(Wait([&] { return s.With([&] { return a.outputs.back()[5] == 180 && a.outputs.back()[3] == 1; }); }), "both motors");

	// A pad takes one output at a time. A game that changes the motors faster than that: what it asked for last
	// is what the pad ends with, and the stop is repeated.
	s.With([&] { a.slow_ms = 40; a.lost = 0; });
	for (int i = 0; i < 40; i++)
	{
		s.manager->SetRumble(0, static_cast<uint8_t>(100 + i), i & 1);
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
	s.manager->SetRumble(0, 0, 0);
	const auto still = [&] { return a.outputs.back()[2] == 0 && a.outputs.back()[3] == 0 && a.outputs.back()[4] == 0 && a.outputs.back()[5] == 0; };
	Check(Wait([&] { return s.With(still); }), "the motors stop");
	Check(s.With([&] { return a.lost; }) == 0, "no output is sent while the pad has not answered the one before");
	const size_t told = s.With([&] { return a.outputs.size(); });
	std::this_thread::sleep_for(std::chrono::milliseconds(1300));
	Check(s.With([&] { return a.outputs.size() == told + 3 && still(); }), "and are told so three times more, and no more");
	s.With([&] { a.slow_ms = 0; });

	// The second one, a copy that wants a PIN and does not hear at first.
	s.Pair(b);
	s.Press(b);
	Check(s.Connected(2, 9000), "a copy that asks for a PIN connects");
	Check(s.With([&] { return s.adapter.pins; }) == 1, "with one PIN");
	Check(Wait([&] { return s.manager->Get(1).connected; }), "and is the second player");

	// Its cable put in to charge it: it stays where it is.
	s.cables.Set({&a});
	std::this_thread::sleep_for(std::chrono::milliseconds(1500));
	Check(PS5BtPads::GetStatus().connected == 2 && s.manager->Get(0).connected && s.manager->Get(1).connected && !s.manager->Get(2).connected,
		"one that is charged stays connected, and the same player");
	PS5BtPads::StartPairing();
	Check(s.Told("connected already"), "and need not be paired");
	s.With([&] { a.reports = false; }); // one that is silent by Bluetooth then is read over the cable
	Check(s.Connected(1, 9000), "a silent one leaves the air");
	Check(Wait([&] { return s.manager->Get(1).connected && s.manager->Get(0).connected != s.manager->Get(2).connected; }), "and is read over its cable");
	const unsigned rejected = s.With([&] { return s.adapter.rejected; });
	s.Press(a);
	Check(Wait([&] { return s.With([&] { return s.adapter.rejected > rejected; }); }), "it is not let in meanwhile");
	s.cables.Set({});
	std::this_thread::sleep_for(std::chrono::milliseconds(1300));
	s.Press(a);
	Check(s.Connected(2), "and is again, unplugged");

	// Switched off and on.
	s.With([&] { s.adapter.Drop(a, 0x13); });
	Check(s.Connected(1), "a pad that is switched off is gone");
	s.Press(a);
	Check(s.Connected(2), "and comes back");
	Check(Wait([&] { return s.manager->Get(1).connected && s.manager->Get(0).connected != s.manager->Get(2).connected; }), "as a player");

	// The adapter pulled out, and in again.
	s.bus.Unplug(port);
	Check(s.RadioIs(Radio::None) && s.Connected(0), "without the adapter there is none");
	Check(Wait([&] { return !s.manager->Get(0).connected && !s.manager->Get(1).connected; }), "and no player");
	a.handle = b.handle = 0;
	s.bus.Plug("/dev/ugen1.4", 0x0A12, 0x0001, &s.adapter);
	Check(s.RadioIs(Radio::Ready), "it is taken again");
	s.Press(a);
	Check(s.Connected(1), "and knows its pads");

	PS5BtPads::ForgetAll();
	Check(s.Connected(0) && PS5BtPads::GetStatus().paired == 0, "forgotten pads are let go");
	{
		std::scoped_lock lock(s.mutex);
		Check(s.file.empty(), "and are not kept");
	}
	s.Stop();
	Check(s.With([&] { return s.adapter.scan; }) == 0, "at the end it can be called no more");
	Check(PS5BtPads::GetStatus().radio == Radio::Off, "and is off");
	Check(console->opened == 0, "the console's own Bluetooth was never opened");
	Check(s.adapter.violations == 0, "nothing was said wrongly");
}

/// A player's first evening with it: the cable, played with, paired, unplugged, the PS button.
static void CableFirst()
{
	Stage s;
	FakePad a;
	a.address = {9, 2, 3, 4, 5, 6};
	a.cross = 200;
	s.adapter.pads = {&a};
	s.bus.Plug("/dev/ugen1.2", 0x0A12, 0x0001, &s.adapter);
	s.cables.Set({&a});
	s.Start(true);
	const auto pressed = [&] {
		const auto slot = s.manager->Get(0);
		return slot.connected && slot.state.buttons == (1u << PS5UsbPadLogic::SDL_SOUTH) && slot.state.pressure[PS5UsbPadLogic::SDL_SOUTH] > 0.78f;
	};
	Check(Wait(pressed), "Cross and its pressure arrive over the cable");
	bool steady = true;
	for (int i = 0; i < 300; i++)
	{
		steady = steady && pressed();
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	Check(steady, "and go on");
	Check(s.RadioIs(Radio::Ready), "the adapter gets ready beside it");
	PS5BtPads::StartPairing();
	Check(s.Told("paired. Unplug"), "it is paired");
	s.cables.Set({});
	Check(Wait([&] { return !s.manager->Get(0).connected; }), "unplugged, it is let go");
	Check(Wait([&] { std::scoped_lock lock(s.cables.mutex); return s.cables.open.empty(); }), "and its node closed");
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	s.Press(a);
	Check(s.Connected(1) && Wait(pressed), "its PS button connects it, and it plays on");
	s.Stop();
	Check(s.adapter.violations == 0, "nothing was said wrongly");
}

static void KeptAndEnded()
{
	Stage s;
	FakePad a;
	a.address = {1, 2, 3, 4, 5, 6};
	a.calls = s.adapter.address;
	s.adapter.pads = {&a};
	s.file = "junk\n060504030201 112233445566\n0605 11\n";
	s.bus.Plug("/dev/ugen1.3", 0x0A12, 0x0001, &s.adapter);
	s.cables.guitar = true;
	s.Start(true);
	Check(s.RadioIs(Radio::Ready) && PS5BtPads::GetStatus().paired == 1, "a pad of an earlier start is known");
	Check(Wait([&] { return s.manager->Get(0).connected && s.manager->Get(0).protocol == PS5UsbPadLogic::Protocol::XInput; }),
		"with USB controllers on, the others are there too");
	s.Press(a);
	Check(s.Connected(1), "and connects");
	const int64_t begun = Now();
	s.Stop();
	Check(Now() - begun < 1500, "the end takes no time");
	Check(a.handle == 0 && s.adapter.disconnects == 1, "and switches the pad off");
	Check(s.adapter.violations == 0, "nothing was said wrongly, kept");
}

static void Failures()
{
	{
		Stage s;
		FakePad stubborn, deaf;
		stubborn.address = {4, 2, 3, 4, 5, 6};
		stubborn.stubborn = true;
		deaf.address = {5, 2, 3, 4, 5, 6};
		deaf.deaf = true;
		s.adapter.pads = {&stubborn, &deaf};
		s.bus.Plug("/dev/ugen1.3", 0x0A12, 0x0001, &s.adapter);
		s.Start();
		Check(s.RadioIs(Radio::Ready), "ready");
		s.cables.Set({&stubborn});
		PS5BtPads::StartPairing();
		Check(s.Told("did not take the pairing"), "a pad that does not keep the address says so");
		Check(PS5BtPads::GetStatus().paired == 0 && !PS5BtPads::GetStatus().pairing, "and is not paired");
		s.Pair(deaf);
		s.Press(deaf);
		Check(Wait([&] { return s.With([&] { return s.adapter.disconnects == 1; }); }, 9000), "a pad without reports is let go");
		Check(PS5BtPads::GetStatus().connected == 0, "and was never there");
		s.Stop();
	}
	{
		Stage s; // the console's chip is there, and one of its maker elsewhere
		const auto port = s.bus.Plug("/dev/ugen1.3", 0x0E8D, 0x3605, &s.adapter);
		s.Start();
		Check(s.RadioIs(Radio::Unsure), "an adapter with the console's maker is left alone");
		Check(s.adapter.resets == 0, "without a word to it");
		s.Stop();
	}
	{
		Stage s(false); // the console's chip is not where it should be
		s.bus.Plug("/dev/ugen1.3", 0x0A12, 0x0001, &s.adapter);
		s.Start();
		Check(s.RadioIs(Radio::Unsure) && s.adapter.resets == 0, "any adapter is, while the console's chip is not seen");
		s.bus.Plug(kConsoleRadioNode, 0x0E8D, 0x3603, nullptr);
		s.Stop();
	}
	{
		Stage s;
		s.adapter.mute = true;
		s.bus.Plug("/dev/ugen1.3", 0x0A12, 0x0001, &s.adapter);
		s.Start();
		Check(s.RadioIs(Radio::Failed, 12000), "an adapter that does not answer");
		std::this_thread::sleep_for(std::chrono::milliseconds(200));
		Check(PS5BtPads::GetStatus().radio == Radio::Failed, "stays so");
		s.Stop();
	}
	{
		Stage s;
		s.adapter.maker = 2;
		s.bus.Plug("/dev/ugen1.3", 0x8087, 0x0A2B, &s.adapter);
		s.Start();
		Check(s.RadioIs(Radio::NeedsFirmware), "an Intel one is not supported");
		std::this_thread::sleep_for(std::chrono::milliseconds(200));
		Check(PS5BtPads::GetStatus().radio == Radio::NeedsFirmware, "and stays so");
		s.Stop();
	}
	{
		Stage s; // Realtek's: its firmware comes, then cannot be had, then is there
		s.adapter.maker = 0x5D, s.adapter.subversion = 0x8761, s.adapter.revision = 0x0B, s.adapter.hci = 0x0A;
		s.bus.Plug("/dev/ugen1.3", 0x2357, 0x0604, &s.adapter);
		s.Start();
		Check(s.RadioIs(Radio::FirmwareComing), "a Realtek adapter's firmware is fetched");
		s.answer = FirmwareAnswer::Missing;
		Check(s.RadioIs(Radio::FirmwareMissing), "it cannot be had");
		s.answer = FirmwareAnswer::Here;
		Check(s.RadioIs(Radio::Ready), "it is loaded, and the adapter gets ready");
		Check(s.adapter.firmware.size() == 1006, "the program and its configuration");
		Check(s.adapter.violations == 0, "nothing was said wrongly, Realtek");
		s.Stop();
	}
}

int main()
{
	const auto bonds = PS5BtPads::ParseBonds("060504030201 112233445566\r\nxx\n");
	Check(bonds.size() == 1 && bonds[0].pad == Address{1, 2, 3, 4, 5, 6} && bonds[0].host == Address{0x66, 0x55, 0x44, 0x33, 0x22, 0x11},
		"the bonds are read");
	Check(PS5BtPads::BondsText(bonds) == "060504030201 112233445566\n", "and written");
	PairAndPlay();
	CableFirst();
	KeptAndEnded();
	Failures();
	std::printf("btpads: %d checks, %d failed\n", s_checked, s_failed);
	return s_failed ? 1 : 0;
}
