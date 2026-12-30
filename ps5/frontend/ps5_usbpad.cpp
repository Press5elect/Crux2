// Crux2 - USB game pads that are not PlayStation controllers: the reading thread.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0+
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// See ps5_usbpad.h. The console's transport is in ps5_usbpad_console.cpp; the rest builds and runs
// on the PC as well, where the tests drive it with a made-up transport.

#include "ps5_usbpad.h"
#include "ps5_priority.h"

#include <algorithm>
#include <chrono>
#include <cstdio>

#ifdef __PROSPERO__
extern "C" void ps5px_log(const char* format, ...);
#define USBPAD_LOG(...) ps5px_log(__VA_ARGS__)
#else
#define USBPAD_LOG(...) (std::fprintf(stderr, __VA_ARGS__), std::fputc('\n', stderr))
#endif

namespace PS5UsbPads
{
	namespace
	{
#ifndef __PROSPERO__
		// Off the console: no USB access.
		class StubTransport final : public Transport
		{
		public:
			bool Start() override { return false; }
			void Stop() override {}
			bool Enumerate(std::vector<DeviceInfo>* devices) override
			{
				devices->clear();
				return false;
			}
			int Open(const DeviceInfo&) override { return -1; }
			int Read(int, uint8_t*, uint32_t, uint32_t) override { return -1; }
			bool Write(int, const uint8_t*, uint32_t) override { return false; }
			void Close(int) override {}
		};
#endif

		constexpr int STOPS_AGAIN = 3; // times a DualShock 3's stop is repeated,
		constexpr double STOP_AGAIN_SECONDS = 0.25; // this far apart
		constexpr double OPEN_RETRY_SECONDS = 5.0; // between tries to open a device that failed to open

		double NowSeconds()
		{
			return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}
	} // namespace

#ifndef __PROSPERO__
	std::unique_ptr<Transport> CreateConsoleTransport()
	{
		return std::make_unique<StubTransport>();
	}
#endif

	namespace
	{
		// The DualShock 3's HID requests on the default pipe.
		constexpr uint8_t HID_GET_REPORT = 0x01, HID_SET_REPORT = 0x09;
		constexpr uint8_t TO_INTERFACE_IN = 0xa1, TO_INTERFACE_OUT = 0x21;

		/// A DualShock 3 sends nothing until asked for feature report 0xF2 (then 0xF5), as Linux's
		/// hid-sony.c wakes it (sixaxis_set_operational_usb).
		bool WakeDualShock3(Transport& t, int handle, uint8_t iface)
		{
			uint8_t buf[17] = {};
			const int f2 = t.Control(handle, TO_INTERFACE_IN, HID_GET_REPORT, 0x03f2, iface, buf, sizeof(buf));
			uint8_t buf5[8] = {};
			const int f5 = t.Control(handle, TO_INTERFACE_IN, HID_GET_REPORT, 0x03f5, iface, buf5, sizeof(buf5));
			if (f2 < 0)
			{
				// The other way some drivers have it: SET_REPORT feature 0xF4 {0x42, 0x0C, 0x00, 0x00}.
				uint8_t enable[4] = {0x42, 0x0c, 0x00, 0x00};
				const int f4 = t.Control(handle, TO_INTERFACE_OUT, HID_SET_REPORT, 0x03f4, iface, enable, sizeof(enable));
				USBPAD_LOG("usb pads: DualShock 3: feature 0xF2 %d, 0xF5 %d, 0xF4 %d", f2, f5, f4);
				return f4 >= 0;
			}
			USBPAD_LOG("usb pads: DualShock 3: woken (feature 0xF2 %d bytes, 0xF5 %d)", f2, f5);
			return true;
		}

		bool SendDualShock3Output(Transport& t, int handle, uint8_t iface, uint8_t large, uint8_t small, uint32_t player)
		{
			auto report = PS5UsbPadLogic::DualShock3OutputReport(large, small, player);
			// (36 bytes, the size Linux's struct sixaxis_output_report has.)
			return t.Control(handle, TO_INTERFACE_OUT, HID_SET_REPORT, 0x0201, iface, report.data(), 36) >= 0;
		}
	} // namespace

	namespace
	{
		PS5GuitarLogic::Kind GuitarKind(const DeviceInfo& d, const PS5UsbPadLogic::HidLayout& layout)
		{
			return PS5GuitarLogic::KindOf(d.vendor, d.product,
				PS5UsbPadLogic::IsXInputInterface(d.interface_class, d.interface_subclass, d.interface_protocol), d.xbox_subtype,
				layout.uses_report_ids);
		}
	} // namespace

	/// A guitar's reports in the boot log: enough of them to see where each fret, the whammy and the
	/// tilt are, should a guitar send something else than is known of its kind.
	void Manager::LogReport(Open& o, const uint8_t* data, size_t size)
	{
		constexpr uint32_t LOGGED = 60;
		if (o.reports_logged >= LOGGED)
			return;
		if (o.last_report.size() == size)
		{
			// The PS3 guitars' sensors and the PS4 and PS5 ones' counters change in every report.
			const size_t from = o.guitar == PS5GuitarLogic::Kind::Ps4 ? 7 : 12;
			const size_t compared = o.guitar == PS5GuitarLogic::Kind::Xbox360 ? size : std::min(size, from);
			const size_t extra = o.guitar == PS5GuitarLogic::Kind::Ps5 ? 41 : 44;
			const bool ps45 = (o.guitar == PS5GuitarLogic::Kind::Ps4 || o.guitar == PS5GuitarLogic::Kind::Ps5) && size >= extra + 4;
			if (std::equal(data, data + compared, o.last_report.begin()) &&
				(!ps45 || std::equal(data + extra, data + extra + 4, o.last_report.begin() + static_cast<std::ptrdiff_t>(extra))))
				return;
		}
		o.last_report.assign(data, data + size);
		o.reports_logged++;
		char text[64 * 2 + 1] = {};
		for (size_t i = 0; i < size && i < 64; i++)
			std::snprintf(text + i * 2, 3, "%02x", data[i]);
		USBPAD_LOG("usb pads: guitar report %u (%u bytes): %s", o.reports_logged, static_cast<unsigned>(size), text);
	}

	/// What a PC says to a pad before it reads it. Some makers' Xbox 360 pads and guitars send only their
	/// status until they are asked for their capabilities (Linux's xpad.c, xpad_start_input; SDL asks
	/// too), and HID ones are told to report changes only (SET_IDLE 0: Linux's usbhid). One that
	/// refuses is read all the same.
	void Manager::StartReports(uint32_t slot)
	{
		Open& o = m_open[slot];
		const bool xbox = o.protocol == PS5UsbPadLogic::Protocol::XInput || o.guitar == PS5GuitarLogic::Kind::Xbox360;
		if (xbox)
		{
			uint8_t capabilities[20] = {};
			const int got = m_transport->Control(o.handle, 0xc1, 0x01, 0x0100, 0, capabilities, sizeof(capabilities));
			const auto light = PS5UsbPadLogic::XInputLightReport(slot);
			const bool lit = m_transport->Write(o.handle, light.data(), static_cast<uint32_t>(light.size()));
			USBPAD_LOG("usb pads: player %u: start request %d, light %s", slot + 5, got,
				lit ? "set" : "not taken");
		}
		else if (o.protocol != PS5UsbPadLogic::Protocol::DualShock3)
		{
			const int got = m_transport->Control(o.handle, TO_INTERFACE_OUT, 0x0a, 0, o.interface_number, nullptr, 0);
			USBPAD_LOG("usb pads: player %u: SET_IDLE %d", slot + 5, got);
		}
	}

	Manager::~Manager()
	{
		Stop();
	}

	bool Manager::Start(std::unique_ptr<Transport> transport, bool threaded)
	{
		if (m_running.load(std::memory_order_acquire) || !transport)
			return m_running.load(std::memory_order_acquire);

		if (!transport->Start())
		{
			USBPAD_LOG("usb pads: no USB access (the transport said no; the lines above say why); "
					   "only the console's own controllers are read");
			return false;
		}
		m_transport = std::move(transport);
		m_next_scan = 0.0;
		m_quit.store(false, std::memory_order_release);
		m_running.store(true, std::memory_order_release);
		USBPAD_LOG("usb pads: looking for USB pads once a second");
		if (threaded)
			m_thread = std::thread([this]() { ThreadMain(); });
		return true;
	}

	void Manager::Stop()
	{
		if (!m_running.load(std::memory_order_acquire))
			return;
		m_quit.store(true, std::memory_order_release);
		if (m_thread.joinable())
			m_thread.join();
		for (uint32_t i = 0; i < MAX_PADS; i++)
			Release(i);
		m_transport->Stop();
		m_transport.reset();
		m_running.store(false, std::memory_order_release);
	}

	void Manager::ThreadMain()
	{
		PS5Priority::SetCurrentThread(PS5Priority::Role::Input);
		while (!m_quit.load(std::memory_order_acquire))
		{
			bool any = false;
			for (const Open& o : m_open)
				any = any || o.used;
			// With pads, each is read with a short wait (the reports come every few
			// milliseconds); without, the thread only looks at the bus now and then.
			PollOnce(NowSeconds(), 4);
			if (!any)
				std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	}

	void Manager::Release(uint32_t slot)
	{
		Open& o = m_open[slot];
		if (o.used && o.handle >= 0 && m_transport)
		{
			if (o.protocol == PS5UsbPadLogic::Protocol::XInput && (o.rumble_sent[0] || o.rumble_sent[1]))
			{
				const auto report = PS5UsbPadLogic::XInputRumbleReport(0, 0);
				m_transport->Write(o.handle, report.data(), static_cast<uint32_t>(report.size()));
			}
			if (o.protocol == PS5UsbPadLogic::Protocol::DualShock3 && (o.rumble_sent[0] || o.rumble_sent[1]))
				SendDualShock3Output(*m_transport, o.handle, o.interface_number, 0, 0, slot + 1);
			m_transport->Close(o.handle);
		}
		if (o.used)
			USBPAD_LOG("usb pads: player %u's pad let go", slot + 5);
		o = Open();
		std::lock_guard lock(m_mutex);
		Slot& s = m_slots[slot];
		s.connected = false;
		s.state = {};
		m_rumble[slot] = {};
	}

	void Manager::Rescan()
	{
		std::vector<DeviceInfo> devices;
		if (!m_transport->Enumerate(&devices))
			return;

		// Pads that went away.
		for (uint32_t i = 0; i < MAX_PADS; i++)
		{
			if (!m_open[i].used)
				continue;
			bool present = false;
			for (const DeviceInfo& d : devices)
				present = present || d.id == m_open[i].id;
			if (!present)
				Release(i);
		}

		// A device that could not be opened is forgotten once it leaves the bus or opens (it is tried again every few seconds meanwhile).
		for (size_t f = 0; f < m_failed_open.size();)
		{
			bool present = false;
			for (const DeviceInfo& d : devices)
				present = present || d.id == m_failed_open[f].id;
			if (present)
				f++;
			else
				m_failed_open.erase(m_failed_open.begin() + static_cast<std::ptrdiff_t>(f));
		}

		// Pads that came: each takes the first free slot.
		for (const DeviceInfo& d : devices)
		{
			bool known = false;
			for (const Open& o : m_open)
				known = known || (o.used && o.id == d.id);
			const double now = NowSeconds();
			FailedOpen* failed = nullptr;
			for (FailedOpen& f : m_failed_open)
			{
				if (f.id == d.id)
					failed = &f;
			}
			if (failed && now < failed->retry_at)
				known = true;
			if (known)
				continue;

			PS5UsbPadLogic::HidLayout layout;
			if (d.interface_class == 0x03 && !d.report_descriptor.empty())
				layout = PS5UsbPadLogic::ParseReportDescriptor(d.report_descriptor.data(), d.report_descriptor.size());
			const PS5GuitarLogic::Kind guitar = GuitarKind(d, layout);
			const PS5UsbPadLogic::Protocol protocol = guitar != PS5GuitarLogic::Kind::None ?
				PS5UsbPadLogic::Protocol::Guitar :
				PS5UsbPadLogic::ClassifyDevice(d.vendor, d.product, d.interface_class, d.interface_subclass, d.interface_protocol, &layout);
			if (protocol == PS5UsbPadLogic::Protocol::None)
				continue;

			uint32_t slot = MAX_PADS;
			for (uint32_t i = 0; i < MAX_PADS && slot == MAX_PADS; i++)
			{
				if (!m_open[i].used)
					slot = i;
			}
			if (slot == MAX_PADS)
				break;

			const int handle = m_transport->Open(d);
			if (handle < 0)
			{
				if (failed)
					failed->retry_at = now + OPEN_RETRY_SECONDS; // (only the first failure is logged)
				else
				{
					USBPAD_LOG("usb pads: %04x:%04x could not be opened (%d); trying again every %.0f s", d.vendor, d.product, handle,
						OPEN_RETRY_SECONDS);
					m_failed_open.push_back({d.id, now + OPEN_RETRY_SECONDS});
				}
				continue;
			}
			if (failed)
			{
				USBPAD_LOG("usb pads: %04x:%04x opened after an earlier failure", d.vendor, d.product);
				m_failed_open.erase(m_failed_open.begin() + (failed - m_failed_open.data()));
			}
			if (protocol == PS5UsbPadLogic::Protocol::DualShock3 && !WakeDualShock3(*m_transport, handle, d.interface_number))
				USBPAD_LOG("usb pads: the DualShock 3 did not take the request that starts its reports; reading it anyway");
			Open& o = m_open[slot];
			o.used = true;
			o.id = d.id;
			o.handle = handle;
			o.protocol = protocol;
			o.layout = std::move(layout);
			o.hid = {};
			o.guitar = guitar;
			o.les_paul = guitar == PS5GuitarLogic::Kind::Xbox360 && PS5GuitarLogic::IsXboxEditionLesPaul(d.vendor, d.product);
			o.waits_for_guide = guitar != PS5GuitarLogic::Kind::None && PS5GuitarLogic::WaitsForGuide(d.vendor, d.product);
			o.interface_number = d.interface_number;
			o.output_sent = false;
			o.rumble_sent = o.rumble_tried = {};
			o.rumble_retry_at = 0.0;
			o.stops_left = 0;
			const char* const kind = protocol == PS5UsbPadLogic::Protocol::Guitar     ? PS5GuitarLogic::KindName(guitar) :
									 protocol == PS5UsbPadLogic::Protocol::XInput     ? "Xbox 360 protocol" :
									 protocol == PS5UsbPadLogic::Protocol::DualShock3 ? "DualShock 3, pressure-sensitive buttons" :
																						"HID";
			USBPAD_LOG("usb pads: %04x:%04x (%s) is player %u, %s, %u buttons", d.vendor, d.product,
				d.name.empty() ? "no name" : d.name.c_str(), slot + 5, kind,
				protocol == PS5UsbPadLogic::Protocol::Hid ? o.layout.button_count : 15u);
			StartReports(slot);

			std::lock_guard lock(m_mutex);
			Slot& s = m_slots[slot];
			s.connected = true;
			s.generation++;
			s.protocol = protocol;
			s.waits_for_guide = o.waits_for_guide;
			s.heard = false;
			s.name = d.name.empty() ? (protocol == PS5UsbPadLogic::Protocol::Guitar     ? "Guitar" :
										  protocol == PS5UsbPadLogic::Protocol::XInput     ? "Xbox 360 Controller" :
										  protocol == PS5UsbPadLogic::Protocol::DualShock3 ? "DualShock 3" :
																							 "USB Controller") :
									  d.name;
			s.state = {};
		}
	}

	void Manager::PollOnce(double now_s, uint32_t read_timeout_ms)
	{
		if (!m_running.load(std::memory_order_acquire))
			return;
		if (now_s >= m_next_scan)
		{
			m_next_scan = now_s + RESCAN_SECONDS;
			Rescan();
		}

		for (uint32_t i = 0; i < MAX_PADS; i++)
		{
			Open& o = m_open[i];
			if (!o.used)
				continue;

			// Every report waiting, the last one wins; a read that fails means the pad is gone.
			uint8_t buffer[64];
			bool changed = false;
			PS5UsbPadLogic::MappedPad mapped;
			for (int n = 0; n < 8; n++)
			{
				const int got = m_transport->Read(o.handle, buffer, sizeof(buffer), n == 0 ? read_timeout_ms : 0);
				if (got < 0)
				{
					Release(i);
					break;
				}
				if (got == 0)
					break;
				if (o.protocol == PS5UsbPadLogic::Protocol::Guitar)
				{
					LogReport(o, buffer, static_cast<size_t>(got));
					PS5GuitarLogic::Guitar g;
					if (PS5GuitarLogic::Decode(o.guitar, buffer, static_cast<size_t>(got), &o.guitar_memory, &g))
					{
						if (o.les_paul)
							std::swap(g.yellow, g.blue);
						mapped = PS5UsbPadLogic::MapGuitar(g);
						changed = true;
					}
				}
				else if (o.protocol == PS5UsbPadLogic::Protocol::XInput)
				{
					changed = PS5UsbPadLogic::DecodeXInputReport(buffer, static_cast<size_t>(got), &mapped) || changed;
				}
				else if (o.protocol == PS5UsbPadLogic::Protocol::DualShock3)
				{
					changed = PS5UsbPadLogic::DecodeDualShock3Report(buffer, static_cast<size_t>(got), &mapped) || changed;
				}
				else if (PS5UsbPadLogic::DecodeHidReport(o.layout, buffer, static_cast<size_t>(got), &o.hid))
				{
					mapped = PS5UsbPadLogic::MapHid(o.layout, o.hid);
					changed = true;
				}
			}
			if (!o.used)
				continue;

			if (o.opened_at < 0.0)
				o.opened_at = now_s;
			// (The guitar that waits for its Xbox button may say that nothing is pressed before it: not input yet.)
			if (changed && !o.input_seen && (!o.waits_for_guide || mapped.buttons != 0))
			{
				o.input_seen = true;
				USBPAD_LOG("usb pads: player %u: the first input came after %.1f s", i + 5, now_s - o.opened_at);
			}
			if (!o.input_seen && !o.started_again && now_s - o.opened_at >= SILENT_SECONDS)
			{
				o.started_again = true;
				USBPAD_LOG("usb pads: player %u: no input in %.0f s (%s); %s", i + 5, SILENT_SECONDS,
					o.waits_for_guide ? "this guitar's Xbox button has to be pressed once" : "nothing pressed, or a silent pad",
					m_transport->ReadState(o.handle).c_str());
				StartReports(i);
			}

			std::array<uint8_t, 2> rumble;
			{
				std::lock_guard lock(m_mutex);
				if (changed)
				{
					m_slots[i].state = mapped;
					m_slots[i].heard = o.input_seen;
				}
				rumble = m_rumble[i];
			}
			// (A write that failed is tried again when the wanted value changes or after a moment, not each
			// round: a failing write can take a good while to give up.)
			const bool retry_due = rumble != o.rumble_tried || now_s >= o.rumble_retry_at;
			if (o.protocol == PS5UsbPadLogic::Protocol::XInput && rumble != o.rumble_sent && retry_due)
			{
				const auto report = PS5UsbPadLogic::XInputRumbleReport(rumble[0], rumble[1]);
				if (m_transport->Write(o.handle, report.data(), static_cast<uint32_t>(report.size())))
				{
					o.rumble_sent = rumble;
				}
				else
				{
					o.rumble_tried = rumble;
					o.rumble_retry_at = now_s + WRITE_RETRY_SECONDS;
				}
			}
			// A DualShock 3: its player's light once (it blinks all four until told), and the rumble.
			// (Its motors run until they are told to stop, so a stop is said STOPS_AGAIN times more.)
			const bool stop_again = o.stops_left > 0 && now_s >= o.stop_again_at && rumble == o.rumble_sent;
			if (o.protocol == PS5UsbPadLogic::Protocol::DualShock3 &&
				(!o.output_sent || ((rumble != o.rumble_sent || stop_again) && retry_due)))
			{
				if (SendDualShock3Output(*m_transport, o.handle, o.interface_number, rumble[0], rumble[1], i + 1))
				{
					if (rumble[0] || rumble[1])
						o.stops_left = 0;
					else
						o.stops_left = (rumble != o.rumble_sent) ? STOPS_AGAIN : std::max(o.stops_left - 1, 0);
					o.stop_again_at = now_s + STOP_AGAIN_SECONDS;
					o.rumble_sent = rumble;
					o.output_sent = true;
				}
				else
				{
					o.rumble_tried = rumble;
					o.rumble_retry_at = now_s + WRITE_RETRY_SECONDS;
					if (!o.output_sent)
					{
						o.output_sent = true; // (tried once: not every report is taken)
						USBPAD_LOG("usb pads: the DualShock 3 did not take its light and rumble report");
					}
				}
			}
		}
	}

	Slot Manager::Get(uint32_t slot) const
	{
		if (slot >= MAX_PADS)
			return {};
		std::lock_guard lock(m_mutex);
		return m_slots[slot];
	}

	void Manager::SetRumble(uint32_t slot, uint8_t large, uint8_t small)
	{
		if (slot >= MAX_PADS)
			return;
		std::lock_guard lock(m_mutex);
		m_rumble[slot] = {large, small};
	}
} // namespace PS5UsbPads
