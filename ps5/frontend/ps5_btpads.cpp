// Crux2 - DualShock 3 pads by Bluetooth. See ps5_btpads.h.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The adapter's thread is made from Cemu-PS5's (WiiRemotes.cpp, WiiRemoteRadio.cpp, by Press5elect,
// GPL-3.0-or-later). Core Specification, Vol 4 Part B: a controller has the class e0/01/01; commands go to
// the control endpoint, events come on an interrupt endpoint, data goes both ways on bulk ones.

#include "ps5_btpads.h"
#include "ps5_priority.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <utility>
#include <array>
#include <deque>

namespace PS5BtPads
{
	using namespace ps5::usb;
	using ps5::bluetooth::Address;
	using ps5::bluetooth::Bond;
	using ps5::bluetooth::Ds3Host;
	using ps5::bluetooth::Text;
	using Clock = std::chrono::steady_clock;
	using std::chrono::milliseconds;

	namespace
	{
		// What the pages ask and wish, kept while no transport runs too.
		struct Desk
		{
			std::mutex mutex;
			Status status;
			Clock::time_point pair_until{};
			bool pair = false, forget = false;
		};
		Desk& TheDesk()
		{
			static Desk desk;
			return desk;
		}

		// A pad's handle here has this bit, and no USB transport's: those are small numbers, with bit 30 on top for one
		// that came through the ugen nodes (ps5_usbpad_console.cpp).
		constexpr int HANDLES = 0x20000000;
		constexpr bool IsOurs(int handle) { return (handle & HANDLES) != 0; }
		constexpr uint64_t ID_BIT = uint64_t(1) << 63;

		uint64_t IdOf(const Address& a)
		{
			uint64_t id = ID_BIT;
			for (size_t i = 0; i < a.size(); i++)
				id |= static_cast<uint64_t>(a[i]) << (8 * i);
			return id;
		}

		/// The pad's reports have addresses the way they are written, HCI the other way round.
		Address FromReport(const uint8_t* bytes)
		{
			Address a;
			std::reverse_copy(bytes, bytes + 6, a.begin());
			return a;
		}

		struct Adapter
		{
			std::shared_ptr<Device> device;
			std::string path, name;
			uint8_t interface_number = 0, events = 0x81, data_in = 0x82, data_out = 0x02;
			uint16_t event_size = 16;
		};

		bool IsBluetooth(const Identity& id) { return id.deviceClass == 0xE0 && id.subclass == 0x01 && id.protocol == 0x01; }
		// The makers of the console's own chips: 0e8d:3603, 0e8d:3605, 1286:2059 were seen.
		bool CouldBeTheConsoles(const Identity& id) { return id.vendor == 0x0E8D || id.vendor == 0x1286; }

		bool FindEndpoints(const std::vector<uint8_t>& configuration, Adapter& a)
		{
			if (configuration.empty())
				return true; // where the specification puts them
			for (const Interface& i : Interfaces(configuration))
			{
				if (i.interfaceClass != 0xE0 || i.subclass != 0x01 || i.protocol != 0x01)
					continue;
				uint8_t events = 0, in = 0, out = 0;
				uint16_t size = 0;
				for (const Endpoint& e : i.endpoints)
				{
					if (e.type == 3 && e.In() && !events)
						events = e.address, size = e.size;
					else if (e.type == 2 && e.In() && !in)
						in = e.address;
					else if (e.type == 2 && !e.In() && !out)
						out = e.address;
				}
				if (!events || !in || !out || !size)
					continue;
				a.interface_number = i.number;
				a.events = events;
				a.event_size = size;
				a.data_in = in;
				a.data_out = out;
				return true;
			}
			return false;
		}

		class BtTransport final : public PS5UsbPads::Transport
		{
		public:
			BtTransport(std::unique_ptr<PS5UsbPads::Transport> usb, Services services, bool all_usb)
				: m_usb(std::move(usb))
				, m_services(std::move(services))
				, m_all_usb(all_usb)
			{
			}
			~BtTransport() override { Stop(); }

			bool Start() override
			{
				m_usb_ok = m_usb && m_usb->Start();
				if (!m_services.bus)
					return m_usb_ok;
				if (m_services.load)
					m_bonds = ParseBonds(m_services.load());
				m_stop = false;
				SetRadio(Radio::None);
				CountPaired();
				m_thread = std::thread([this] { Run(); });
				return true;
			}

			void Stop() override
			{
				if (m_thread.joinable())
				{
					{
						std::scoped_lock lock(m_mutex);
						m_stop = true;
						m_wake.notify_all();
					}
					m_thread.join();
					Desk& desk = TheDesk();
					std::scoped_lock lock(desk.mutex);
					desk.status = {};
					desk.pair = false;
				}
				if (m_usb_ok)
					m_usb->Stop();
				m_usb_ok = false;
			}

			bool Enumerate(std::vector<PS5UsbPads::DeviceInfo>* devices) override
			{
				devices->clear();
				const bool usb = m_usb_ok && m_usb->Enumerate(devices);
				if (!m_all_usb)
					std::erase_if(*devices, [](const auto& d) { return !PS5UsbPadLogic::IsDualShock3(d.vendor, d.product); });
				Wishes();
				std::scoped_lock lock(m_mutex);
				for (const auto& [address, pad] : m_pads)
				{
					PS5UsbPads::DeviceInfo d;
					d.id = IdOf(address);
					d.vendor = 0x054c;
					d.product = 0x0268;
					d.interface_class = 0x03;
					d.name = "DualShock 3 (Bluetooth)";
					devices->push_back(std::move(d));
				}
				return usb || m_services.bus;
			}

			int Open(const PS5UsbPads::DeviceInfo& device) override
			{
				if (device.id & ID_BIT)
				{
					std::scoped_lock lock(m_mutex);
					for (auto& [address, pad] : m_pads)
						if (IdOf(address) == device.id)
						{
							const int handle = m_next++;
							m_handles[handle] = {address, pad.connection};
							return handle;
						}
					return -1;
				}
				const int handle = m_usb->Open(device);
				if (handle < 0 || !PS5UsbPadLogic::IsDualShock3(device.vendor, device.product))
					return handle;
				// One that is connected and is only charged stays where it is, the same player (Linux keeps the
				// link as well). It is asked for again every few seconds: once the link is silent, the cable counts.
				uint8_t about[17] = {};
				Address address{};
				if (m_usb->Control(handle, 0xa1, 0x01, 0x03f2, device.interface_number, about, sizeof(about)) >= 10)
					address = FromReport(about + 4);
				{
					std::unique_lock lock(m_mutex);
					const auto pad = m_pads.find(address);
					if (pad != m_pads.end() && Clock::now() - pad->second.heard < milliseconds(1000))
					{
						lock.unlock();
						m_usb->Close(handle);
						m_charged = Clock::now();
						return -1;
					}
				}
				m_cabled[handle] = {address, device.interface_number};
				TellCabled();
				return handle;
			}

			int Read(int handle, uint8_t* buffer, uint32_t size, uint32_t timeout_ms) override
			{
				if (!IsOurs(handle))
					return m_usb->Read(handle, buffer, size, timeout_ms);
				std::unique_lock lock(m_mutex);
				Pad* pad = PadOf(handle);
				if (pad && pad->reports.empty() && timeout_ms)
				{
					m_heard.wait_for(lock, milliseconds(timeout_ms), [&] {
						pad = PadOf(handle);
						return !pad || !pad->reports.empty();
					});
				}
				if (!pad)
					return -1;
				if (pad->reports.empty())
					return 0;
				const std::vector<uint8_t> report = std::move(pad->reports.front());
				pad->reports.pop_front();
				const size_t n = std::min<size_t>(size, report.size());
				std::memcpy(buffer, report.data(), n);
				return static_cast<int>(n);
			}

			bool Write(int handle, const uint8_t* data, uint32_t size) override
			{
				return !IsOurs(handle) && m_usb->Write(handle, data, size);
			}

			int Control(int handle, uint8_t request_type, uint8_t request, uint16_t value, uint16_t index, uint8_t* data,
				uint16_t length) override
			{
				if (!IsOurs(handle))
					return m_usb->Control(handle, request_type, request, value, index, data, length);
				std::scoped_lock lock(m_mutex);
				if (!PadOf(handle))
					return -1;
				if (request == 0x09 && value == 0x0201) // the rumble and the light
				{
					m_out.emplace_back(m_handles[handle].address, std::vector<uint8_t>(data, data + length));
					return length;
				}
				if (request == 0x01) // (its reports are on already)
					std::memset(data, 0, length);
				return length;
			}

			void Close(int handle) override
			{
				if (IsOurs(handle))
				{
					std::scoped_lock lock(m_mutex);
					m_handles.erase(handle);
					return;
				}
				m_usb->Close(handle);
				if (m_cabled.erase(handle))
					TellCabled();
			}

			std::string ReadState(int handle) override { return IsOurs(handle) ? std::string() : m_usb->ReadState(handle); }

		private:
			struct Pad
			{
				uint32_t connection = 0;
				std::deque<std::vector<uint8_t>> reports; // the newest few
				Clock::time_point heard{}; // the last one
			};
			struct Handle
			{
				Address address{};
				uint32_t connection = 0; // a pad that came back is another one: the old handle's reads fail
			};
			struct Cabled
			{
				Address address{};
				uint8_t interface_number = 0;
			};

			Pad* PadOf(int handle)
			{
				const auto h = m_handles.find(handle);
				if (h == m_handles.end())
					return nullptr;
				const auto p = m_pads.find(h->second.address);
				return p != m_pads.end() && p->second.connection == h->second.connection ? &p->second : nullptr;
			}

			void Tell(const std::string& text)
			{
				Log("bluetooth pads: %s", text.c_str());
				if (m_services.tell)
					m_services.tell(text);
			}

			void SetRadio(Radio radio, const std::string& adapter = {})
			{
				Desk& desk = TheDesk();
				std::scoped_lock lock(desk.mutex);
				desk.status.radio = radio;
				desk.status.adapter = adapter;
			}

			void CountPaired()
			{
				Desk& desk = TheDesk();
				std::scoped_lock lock(desk.mutex, m_mutex);
				desk.status.paired = static_cast<size_t>(
					std::count_if(m_bonds.begin(), m_bonds.end(), [&](const Bond& b) { return m_host == Address{} || b.host == m_host; }));
				desk.status.connected = m_pads.size();
			}

			void TellCabled()
			{
				std::scoped_lock lock(m_mutex);
				m_cabled_now.clear();
				for (const auto& [handle, c] : m_cabled)
					if (c.address != Address{})
						m_cabled_now.push_back(c.address);
				m_cabled_changed = true;
			}

			// What the pages asked for; on the pads' thread, which is the one that may talk to a pad's cable.
			void Wishes()
			{
				bool pair, late, forget;
				Radio radio;
				{
					Desk& desk = TheDesk();
					std::scoped_lock lock(desk.mutex);
					pair = desk.pair;
					late = pair && Clock::now() >= desk.pair_until;
					forget = std::exchange(desk.forget, false);
					radio = desk.status.radio;
					if (late)
						desk.pair = false;
				}
				if (forget)
				{
					{
						std::scoped_lock lock(m_mutex);
						m_bonds.clear();
						m_bonds_changed = true;
					}
					Save();
					CountPaired();
				}
				if (!pair)
					return;
				if (late)
				{
					Tell(radio != Radio::Ready ? std::string("No PS3 controller was paired: ") + RadioText(radio) :
												 std::string("No PS3 controller was paired: none was found on a USB cable."));
					return;
				}
				Address host;
				{
					std::scoped_lock lock(m_mutex);
					host = m_host;
				}
				if (radio == Radio::Ready && m_cabled.empty() && Clock::now() - m_charged < std::chrono::seconds(6))
				{
					StopPairing();
					Tell("This PS3 controller is paired and connected already.");
					return;
				}
				if (radio != Radio::Ready || host == Address{} || m_cabled.empty())
					return; // waited for
				StopPairing();
				size_t done = 0;
				for (auto& [handle, c] : m_cabled)
					done += PairOne(handle, c, host);
				if (done)
				{
					TellCabled();
					Save();
					CountPaired();
					Tell(done == 1 ? "PS3 controller paired. Unplug the cable, then press its PS button." :
									 std::to_string(done) + " PS3 controllers paired. Unplug them, then press the PS button on each.");
				}
				else
				{
					Tell("The PS3 controller did not take the pairing. Unplug it, plug it in again and try once more.");
				}
			}

			bool PairOne(int handle, Cabled& c, const Address& host)
			{
				constexpr uint8_t IN = 0xa1, OUT = 0x21, GET = 0x01, SET = 0x09;
				uint8_t about[17] = {};
				const int f2 = m_usb->Control(handle, IN, GET, 0x03f2, c.interface_number, about, sizeof(about));
				if (f2 >= 10)
					c.address = FromReport(about + 4);
				if (c.address == Address{})
				{
					Log("bluetooth pads: the pad does not say its address (%d)", f2);
					return false;
				}
				uint8_t set[8] = {0x01, 0x00};
				std::reverse_copy(host.begin(), host.end(), set + 2);
				const int f5 = m_usb->Control(handle, OUT, SET, 0x03f5, c.interface_number, set, sizeof(set));
				uint8_t now[8] = {};
				const int back = m_usb->Control(handle, IN, GET, 0x03f5, c.interface_number, now, sizeof(now));
				if (f5 < 0 || (back >= 8 && FromReport(now + 2) != host))
				{
					Log("bluetooth pads: %s did not keep the adapter's address (%d, %d)", Text(c.address).c_str(), f5, back);
					return false;
				}
				Log("bluetooth pads: %s calls %s from now on%s", Text(c.address).c_str(), Text(host).c_str(),
					back >= 8 ? "" : " (it could not be read back)");
				std::scoped_lock lock(m_mutex);
				std::erase_if(m_bonds, [&](const Bond& b) { return b.pad == c.address; }); // it knows one host only
				if (m_bonds.size() >= 16)
					m_bonds.erase(m_bonds.begin());
				m_bonds.push_back({c.address, host});
				m_bonds_changed = true;
				return true;
			}

			void Save()
			{
				std::string text;
				{
					std::scoped_lock lock(m_mutex);
					text = BondsText(m_bonds);
				}
				if (m_services.save && !m_services.save(text))
					Log("bluetooth pads: the paired pads could NOT be saved");
			}

			// ---------------------------------------------------------- the adapter's thread

			void Run();
			void RunAdapter(Adapter& adapter, bool& unusable);
			bool Stopping()
			{
				std::scoped_lock lock(m_mutex);
				return m_stop;
			}

			std::unique_ptr<PS5UsbPads::Transport> m_usb;
			Services m_services;
			const bool m_all_usb;
			bool m_usb_ok = false;
			std::map<int, Cabled> m_cabled; // the pads' thread alone, as the next two
			Clock::time_point m_charged{}; // when one on a cable was seen to be connected already
			int m_next = HANDLES;

			std::mutex m_mutex; // guards what follows
			std::condition_variable m_heard, m_wake;
			bool m_stop = false;
			std::map<Address, Pad> m_pads;
			std::map<int, Handle> m_handles;
			std::deque<std::pair<Address, std::vector<uint8_t>>> m_out;
			std::vector<Bond> m_bonds;
			std::vector<Address> m_cabled_now;
			bool m_bonds_changed = false, m_cabled_changed = false;
			Address m_host{};
			uint32_t m_connections = 0;
			std::thread m_thread;
		};

		void BtTransport::Run()
		{
			PS5Priority::SetCurrentThread(PS5Priority::Role::Input);
			struct Seen // what a node is, for as long as it is there
			{
				uint64_t identity = 0;
				Identity is;
				int error = 0;
				bool unusable = false;
				Clock::time_point again{};
			};
			std::map<std::string, Seen> seen;
			Radio said = Radio::Off;
			int said_error = 0;
			while (!Stopping())
			{
				std::vector<Node> nodes;
				errno = 0;
				const bool listed = m_services.bus->List(nodes);
				const int list_error = listed ? 0 : errno ? errno : EACCES;
				std::erase_if(seen, [&](const auto& known) {
					return std::none_of(nodes.begin(), nodes.end(),
						[&](const Node& node) { return node.path == known.first && node.identity == known.second.identity; });
				});
				const bool console_there =
					std::any_of(nodes.begin(), nodes.end(), [](const Node& node) { return node.path == kConsoleRadioNode; });

				Adapter adapter;
				Radio radio = list_error ? Radio::NoAccess : Radio::None;
				int error = list_error;
				std::string name;
				for (const Node& node : nodes)
				{
					if (node.path == kConsoleRadioNode)
						continue; // the console's own chip: not even opened
					auto at = seen.find(node.path);
					const auto now = Clock::now();
					std::shared_ptr<Device> device;
					if (at == seen.end() || (at->second.error && now >= at->second.again))
					{
						Seen s;
						s.identity = node.identity;
						device = m_services.bus->Open(node, s.error);
						if (device && !device->Identify(s.is))
						{
							s.error = errno ? errno : EIO;
							device.reset();
						}
						if (s.error) // (busy: the USB pads' look at it, over in a moment)
							s.again = now + std::chrono::seconds(s.error == EBUSY ? 1 : 10);
						else if (IsBluetooth(s.is))
							Log("bluetooth pads: %s is a Bluetooth adapter (%04x:%04x %s)", node.path.c_str(), s.is.vendor, s.is.product,
								s.is.name.c_str());
						at = seen.insert_or_assign(node.path, s).first;
					}
					Seen& s = at->second;
					if (s.error)
					{
						if (radio == Radio::None && (s.error == EPERM || s.error == EACCES))
							radio = Radio::NoAccess, error = s.error;
						continue;
					}
					if (!IsBluetooth(s.is))
						continue;
					char ids[16];
					std::snprintf(ids, sizeof(ids), "%04x:%04x", s.is.vendor, s.is.product);
					name = ids;
					// The console's chip is at its known node. One of its makers' elsewhere, or any while that node is
					// missing, could be it: a reset would take the DualSense away from the system.
					if (CouldBeTheConsoles(s.is) || !console_there)
					{
						radio = Radio::Unsure;
						if (!std::exchange(s.unusable, true))
							Log("bluetooth pads: %s (%s) could be the console's own Bluetooth: left alone", node.path.c_str(), ids);
						continue;
					}
					if (s.unusable)
					{
						radio = Radio::Failed;
						continue;
					}
					if (!device)
						device = m_services.bus->Open(node, s.error);
					if (!device)
					{
						error = s.error;
						radio = s.error == EBUSY ? Radio::Busy : Radio::Failed;
						s.again = now + std::chrono::seconds(s.error == EBUSY ? 1 : 10);
						continue;
					}
					if (!FindEndpoints(device->Configuration(), adapter))
					{
						Log("bluetooth pads: %s: its endpoints are not a Bluetooth adapter's", node.path.c_str());
						s.unusable = true;
						radio = Radio::Failed;
						continue;
					}
					adapter.device = std::move(device);
					adapter.path = node.path;
					adapter.name = ids;
					break;
				}
				if (adapter.device)
				{
					said = Radio::Off;
					SetRadio(Radio::Starting, adapter.name);
					bool unusable = false;
					RunAdapter(adapter, unusable);
					adapter.device.reset(); // closed before anything else is looked at
					{
						std::scoped_lock lock(m_mutex);
						m_pads.clear();
						m_out.clear();
						m_host = {};
						m_heard.notify_all();
					}
					CountPaired();
					if (unusable) // until it is plugged in again; its state stays to be seen
						seen[adapter.path].unusable = true;
					else
						seen.erase(adapter.path);
				}
				else
				{
					// (What an adapter failed with says more than that it failed.)
					const Radio before = GetStatus().radio;
					if (radio != Radio::Failed || (before != Radio::NeedsFirmware && before != Radio::Failed))
						SetRadio(radio, name);
					if (radio != said || error != said_error)
						Log("bluetooth pads: %s (%zu USB devices, errno %d)", RadioText(radio), nodes.size(), error);
					said = radio;
					said_error = error;
				}
				std::unique_lock lock(m_mutex);
				m_wake.wait_for(lock, milliseconds(m_services.look_ms), [&] { return m_stop; });
			}
		}

		void BtTransport::RunAdapter(Adapter& adapter, bool& unusable)
		{
			const auto begun = Clock::now();
			const auto time = [&] { return std::chrono::duration_cast<milliseconds>(Clock::now() - begun).count(); };
			Device& device = *adapter.device;

			// the transfers: reads of events, reads of data, one write
			constexpr int EVENTS = 2, DATAS = 4, OUT = EVENTS + DATAS;
			constexpr uint32_t IN_SIZE = 1024;
			int error = device.Channels(OUT + 1);
			if (!error)
				error = device.OpenChannel(OUT, adapter.data_out, 1024);
			for (int i = 0; i < EVENTS && !error; i++)
				error = device.OpenChannel(i, adapter.events, adapter.event_size);
			for (int i = 0; i < DATAS && !error; i++)
				error = device.OpenChannel(EVENTS + i, adapter.data_in, IN_SIZE);
			if (error)
			{
				Log("bluetooth pads: %s: its endpoints could not be opened (errno %d)", adapter.path.c_str(), error);
				SetRadio(error == EBUSY ? Radio::Busy : Radio::Failed, adapter.name);
				unusable = true;
				return;
			}
			Log("bluetooth pads: %s opened at %s: events %02x, data %02x and %02x", adapter.name.c_str(), adapter.path.c_str(), adapter.events,
				adapter.data_in, adapter.data_out);

			bool changed = false;
			Ds3Host::Hooks hooks;
			hooks.came = [&](const Address& address) {
				std::scoped_lock lock(m_mutex);
				Pad& pad = m_pads[address];
				pad = {};
				pad.connection = ++m_connections;
				pad.heard = Clock::now();
				changed = true;
			};
			hooks.left = [&](const Address& address, const char*) {
				std::scoped_lock lock(m_mutex);
				m_pads.erase(address);
				m_heard.notify_all();
				changed = true;
			};
			hooks.report = [&](const Address& address, const uint8_t* report, size_t length) {
				std::scoped_lock lock(m_mutex);
				const auto pad = m_pads.find(address);
				if (pad == m_pads.end())
					return;
				pad->second.heard = Clock::now();
				if (pad->second.reports.size() >= 8) // nobody reads: the newest are kept
					pad->second.reports.pop_front();
				pad->second.reports.emplace_back(report, report + length);
				m_heard.notify_all();
			};
			hooks.log = [](const std::string& line) { Log("%s", line.c_str()); };
			std::vector<Bond> bonds;
			std::vector<Address> cabled;
			{
				std::scoped_lock lock(m_mutex);
				bonds = m_bonds;
				cabled = m_cabled_now;
				m_bonds_changed = m_cabled_changed = false;
			}
			Ds3Host host(bonds, std::move(hooks), 0);
			host.SetCabled(cabled, 0);

			struct Transfer
			{
				bool running = false, clear = false;
				int failures = 0;
				int64_t after = 0;
			};
			std::array<Transfer, OUT + 1> transfers;
			std::vector<uint8_t> events, data; // what has not come whole
			int64_t ask_again = 0;
			bool gone = false, ready = false, out_failed = false;
			int refused = 0;
			while (!gone)
			{
				const int64_t now = time();
				std::deque<std::pair<Address, std::vector<uint8_t>>> out;
				bool new_bonds, new_cabled, stop;
				{
					std::scoped_lock lock(m_mutex);
					out.swap(m_out);
					stop = m_stop;
					if ((new_bonds = std::exchange(m_bonds_changed, false)))
						bonds = m_bonds;
					if ((new_cabled = std::exchange(m_cabled_changed, false)))
						cabled = m_cabled_now;
				}
				if (new_cabled)
					host.SetCabled(cabled, now);
				if (new_bonds)
					host.SetBonds(bonds, now);
				for (const auto& [address, report] : out)
					host.Send(address, report.data(), report.size());
				if (stop)
					host.Close(now);
				host.Tick(now);

				const Ds3Host::State state = host.Now();
				if (state == Ds3Host::State::Closed)
					break;
				if (state == Ds3Host::State::NeedsFirmware || state == Ds3Host::State::Silent)
				{
					SetRadio(state == Ds3Host::State::Silent ? Radio::Failed : Radio::NeedsFirmware, adapter.name);
					unusable = true;
					break;
				}
				if (state == Ds3Host::State::WantsFirmware && !stop && now >= ask_again)
				{
					ask_again = now + 250;
					std::vector<uint8_t> firmware, configuration;
					const FirmwareAnswer answer =
						m_services.firmware ? m_services.firmware(*host.Chip(), firmware, configuration) : FirmwareAnswer::Missing;
					if (answer == FirmwareAnswer::Here)
						host.Load(firmware, configuration, now);
					SetRadio(answer == FirmwareAnswer::Here   ? Radio::Starting :
							 answer == FirmwareAnswer::Coming ? Radio::FirmwareComing :
																Radio::FirmwareMissing,
						adapter.name);
				}
				if (state == Ds3Host::State::Ready && !std::exchange(ready, true))
				{
					{
						std::scoped_lock lock(m_mutex);
						m_host = host.Host();
					}
					SetRadio(Radio::Ready, adapter.name);
					changed = true;
				}
				if (std::exchange(changed, false))
					CountPaired();

				for (int i = 0; i < OUT && !gone; i++)
				{
					Transfer& t = transfers[static_cast<size_t>(i)];
					if (t.running || now < t.after)
						continue;
					const int failed = device.Submit(i, i < EVENTS ? adapter.event_size : IN_SIZE, t.clear);
					t.clear = false;
					t.running = !failed;
					gone = MeansGone(failed);
					if (failed)
						t.after = now + 200;
				}
				Ds3Host::Packet packet;
				while (!gone && !transfers[OUT].running && now >= transfers[OUT].after && host.Next(packet))
				{
					if (packet.command)
					{
						const int failed =
							device.Control(0x20, 0, 0, adapter.interface_number, packet.bytes.data(), static_cast<uint16_t>(packet.bytes.size()));
						gone = MeansGone(failed);
						if (failed && refused++ % 20 == 0)
							Log("bluetooth pads: the adapter did not take command %02x%02x (errno %d)", packet.bytes[1], packet.bytes[0], failed);
					}
					else if (packet.bytes.size() <= 1024)
					{
						Transfer& t = transfers[OUT];
						std::memcpy(device.Data(OUT), packet.bytes.data(), packet.bytes.size());
						const int failed = device.Submit(OUT, static_cast<uint32_t>(packet.bytes.size()), t.clear);
						t.clear = false;
						t.running = !failed;
						gone = MeansGone(failed);
					}
				}
				if (gone)
					break;

				device.Wait(host.AnyLink() ? 4 : 50);
				Ended ended;
				for (Device::Next next; !gone && (next = device.Collect(ended)) != Device::Next::None;)
				{
					if (next == Device::Next::Gone)
					{
						gone = true;
						break;
					}
					if (ended.channel < 0 || ended.channel > OUT)
						continue;
					Transfer& t = transfers[static_cast<size_t>(ended.channel)];
					t.running = false;
					const int64_t at = time();
					if (!ended.ok)
					{
						if (ended.channel == OUT ? !std::exchange(out_failed, true) : t.failures == 0)
							Log("bluetooth pads: transfer %d ended with USB error %d", ended.channel, ended.error);
						++t.failures;
						t.clear = true;
						t.after = at + std::min(20 * t.failures, 1000);
						continue;
					}
					t.failures = 0;
					const uint8_t* bytes = device.Data(ended.channel);
					if (ended.channel < EVENTS)
					{
						events.insert(events.end(), bytes, bytes + ended.length);
						size_t from = 0;
						while (events.size() - from >= 2 && events.size() - from >= 2u + events[from + 1])
						{
							const size_t whole = 2u + events[from + 1];
							host.Event(events.data() + from, whole, at);
							from += whole;
						}
						events.erase(events.begin(), events.begin() + static_cast<std::ptrdiff_t>(from));
						if (ended.length < adapter.event_size) // a piece that is not full is an event's last
							events.clear();
					}
					else if (ended.channel < OUT)
					{
						data.insert(data.end(), bytes, bytes + ended.length);
						size_t from = 0;
						while (data.size() - from >= 4)
						{
							const size_t whole = 4u + (data[from + 2] | data[from + 3] << 8);
							if (whole > 4 + 4096)
							{
								from = data.size(); // not a packet
								break;
							}
							if (data.size() - from < whole)
								break;
							host.Data(data.data() + from, whole, at);
							from += whole;
						}
						if (ended.length < IN_SIZE) // a read that was not full ends a packet
							from = data.size();
						data.erase(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(from));
					}
				}
			}
			Log("bluetooth pads: %s %s", adapter.name.c_str(), gone ? "was unplugged" : unusable ? "cannot be used" : "is let go");
		}
	} // namespace

	const char* RadioText(Radio radio)
	{
		switch (radio)
		{
			case Radio::Off:
				return "Bluetooth controllers are switched off.";
			case Radio::None:
				return "No Bluetooth adapter is plugged in.";
			case Radio::NoAccess:
				return "The console's USB devices cannot be read.";
			case Radio::Busy:
				return "The Bluetooth adapter is in use by another program.";
			case Radio::Unsure:
				return "The adapter cannot be told from the console's own Bluetooth and is left alone.";
			case Radio::Starting:
				return "The Bluetooth adapter is starting.";
			case Radio::FirmwareComing:
				return "The adapter's firmware is being downloaded.";
			case Radio::FirmwareMissing:
				return "The adapter's firmware could not be downloaded. Check the network.";
			case Radio::NeedsFirmware:
				return "This Bluetooth adapter is not supported.";
			case Radio::Failed:
				return "The Bluetooth adapter does not work. Unplug it and plug it in again.";
			case Radio::Ready:
				return "The Bluetooth adapter is ready.";
		}
		return "";
	}

	Status GetStatus()
	{
		Desk& desk = TheDesk();
		std::scoped_lock lock(desk.mutex);
		Status status = desk.status;
		status.pairing = desk.pair;
		return status;
	}

	void StartPairing()
	{
		Desk& desk = TheDesk();
		std::scoped_lock lock(desk.mutex);
		desk.pair = true;
		desk.pair_until = Clock::now() + std::chrono::seconds(PAIRING_SECONDS);
	}

	void StopPairing()
	{
		Desk& desk = TheDesk();
		std::scoped_lock lock(desk.mutex);
		desk.pair = false;
	}

	void ForgetAll()
	{
		Desk& desk = TheDesk();
		std::scoped_lock lock(desk.mutex);
		desk.forget = true;
	}

	// One line a pad: its address and the adapter's, as they are written.
	std::string BondsText(const std::vector<Bond>& bonds)
	{
		std::string text;
		for (const Bond& bond : bonds)
		{
			for (const Address* a : {&bond.pad, &bond.host})
			{
				char hex[20];
				std::snprintf(hex, sizeof(hex), "%02x%02x%02x%02x%02x%02x", (*a)[5], (*a)[4], (*a)[3], (*a)[2], (*a)[1], (*a)[0]);
				text += hex;
				text += a == &bond.pad ? ' ' : '\n';
			}
		}
		return text;
	}

	std::vector<Bond> ParseBonds(const std::string& text)
	{
		std::vector<Bond> bonds;
		for (size_t at = 0; at < text.size() && bonds.size() < 16;)
		{
			size_t end = text.find('\n', at);
			if (end == std::string::npos)
				end = text.size();
			const std::string line = text.substr(at, end - at);
			at = end + 1;
			unsigned v[12];
			int used = 0;
			if (std::sscanf(line.c_str(), "%2x%2x%2x%2x%2x%2x %2x%2x%2x%2x%2x%2x%n", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7],
					&v[8], &v[9], &v[10], &v[11], &used) != 12 ||
				line.size() < 25)
				continue;
			Bond bond;
			for (size_t i = 0; i < 6; i++)
			{
				bond.pad[5 - i] = static_cast<uint8_t>(v[i]);
				bond.host[5 - i] = static_cast<uint8_t>(v[6 + i]);
			}
			bonds.push_back(bond);
		}
		return bonds;
	}

	std::unique_ptr<PS5UsbPads::Transport> WithBluetooth(std::unique_ptr<PS5UsbPads::Transport> usb, Services services, bool all_usb)
	{
		return std::make_unique<BtTransport>(std::move(usb), std::move(services), all_usb);
	}
} // namespace PS5BtPads
