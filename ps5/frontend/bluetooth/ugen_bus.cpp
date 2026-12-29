// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Press5elect
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Cemu-PS5 by Press5elect"; see NOTICE.
//
// Crux2, from Cemu-PS5 (by Press5elect) - the console's USB devices through FreeBSD's ugen nodes (/dev/ugenBUS.ADDRESS).
//
// Written from FreeBSD's own interface: sys/dev/usb/usb_ioctl.h (the SDK has it), and what usb_generic.c and
// usb_dev.c do with it:
//   - USB_FS_INIT gives the node a table of transfers that stays in this process's memory (m_table) for as long as
//     the node is open; USB_FS_OPEN puts an endpoint on one, USB_FS_START sends it off, USB_FS_COMPLETE says which one
//     ended (EBUSY: none) and only then copies its bytes and lengths here, so no byte moves behind the program's back;
//   - poll() wakes when one ended;
//   - a read on an interrupt endpoint has no end of its own until a report comes. USB_FS_STOP cancels it. Closing the
//     node (or USB_FS_UNINIT) waits in the kernel for all of them, so they are stopped and collected first, and a node
//     with one that would not end is left open: a process that waits in the kernel for ever could not be closed;
//   - USB_DO_REQUEST is a control request that waits up to USB_DEFAULT_TIMEOUT, 5 s; a refusal is EPIPE or EIO.
// The console's struct usb_device_info is 8 bytes longer than FreeBSD's, so its call has another number (0xc1785504,
// which other homebrew uses); the device descriptor, whose size USB fixes, is asked for when that one is refused.
#include "usb_bus.h"

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include <dev/usb/usb.h>
#include <dev/usb/usb_ioctl.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>

namespace ps5::usb
{
	namespace
	{
		constexpr size_t kConsoleInfoSize = 0x178;
		static_assert(sizeof(struct usb_device_info) == 0x170 && sizeof(struct usb_device_descriptor) == 18);
		constexpr unsigned long kConsoleInfo = _IOC(IOC_INOUT, 'U', 4, kConsoleInfoSize);
		static_assert(kConsoleInfo == 0xc1785504ul);
		constexpr int kCancelled = 5; // USB_ERR_CANCELLED (dev/usb/usbdi.h, the kernel's)
		constexpr uint16_t kShortOk = 0x0004; // USB_SHORT_XFER_OK (the same file)

		class UgenDevice final : public Device
		{
		public:
			UgenDevice(int fd, std::string path) : m_fd(fd), m_path(std::move(path)) {}

			~UgenDevice() override
			{
				if (!m_table)
				{
					::close(m_fd);
					return;
				}
				using Clock = std::chrono::steady_clock;
				for (size_t i = 0; i < m_channels.size(); ++i)
					Cancel(static_cast<int>(i));
				const auto until = Clock::now() + std::chrono::milliseconds(500);
				const auto running = [&] { return std::any_of(m_channels.begin(), m_channels.end(), [](const Channel& c) { return c.running; }); };
				bool gone = false;
				while (running() && !gone && Clock::now() < until)
				{
					Ended ended;
					const Next next = Collect(ended);
					gone = next == Next::Gone;
					if (next == Next::None)
						Wait(10);
				}
				if (running() && !gone)
				{
					// the kernel would wait for it: the node, the table and the buffers stay as they are
					Log("usb: %s: a transfer did not end in 0.5 s; the node stays open until Crux2 ends", m_path.c_str());
					(void)m_table.release();
					(void)new std::vector<Channel>(std::move(m_channels));
					return;
				}
				struct usb_fs_uninit uninit{};
				(void)::ioctl(m_fd, USB_FS_UNINIT, &uninit);
				::close(m_fd);
			}

			bool Identify(Identity& identity) override
			{
				alignas(8) uint8_t info[kConsoleInfoSize]{};
				const auto* fields = reinterpret_cast<const struct usb_device_info*>(info);
				if (::ioctl(m_fd, kConsoleInfo, info) == 0)
				{
					identity.vendor = fields->udi_vendorNo;
					identity.product = fields->udi_productNo;
					identity.deviceClass = fields->udi_class;
					identity.subclass = fields->udi_subclass;
					identity.protocol = fields->udi_protocol;
					const auto text = [](const char* s, size_t room) { return std::string(s, ::strnlen(s, room)); };
					identity.name = text(fields->udi_vendor, sizeof(fields->udi_vendor)) + " " + text(fields->udi_product, sizeof(fields->udi_product));
					return true;
				}
				struct usb_device_descriptor device{};
				if (::ioctl(m_fd, USB_GET_DEVICE_DESC, &device) != 0)
					return false;
				identity.vendor = UGETW(device.idVendor);
				identity.product = UGETW(device.idProduct);
				identity.deviceClass = device.bDeviceClass;
				identity.subclass = device.bDeviceSubClass;
				identity.protocol = device.bDeviceProtocol;
				return true;
			}

			std::vector<uint8_t> Configuration() override
			{
				std::vector<uint8_t> bytes(1024);
				struct usb_gen_descriptor get{};
				get.ugd_data = bytes.data();
				get.ugd_maxlen = static_cast<uint16_t>(bytes.size());
				get.ugd_config_index = USB_UNCONFIG_INDEX; // the one in use, the kernel's copy
				if (::ioctl(m_fd, USB_GET_FULL_DESC, &get) == 0 && get.ugd_actlen >= sizeof(struct usb_config_descriptor))
				{
					bytes.resize(std::min<size_t>(get.ugd_actlen, bytes.size()));
					return bytes;
				}
				if (m_path == kConsoleRadioNode) // the console's own chip is not asked anything the system did not ask
					return {};
				struct usb_ctl_request ask{};
				ask.ucr_data = bytes.data();
				ask.ucr_flags = kShortOk;
				ask.ucr_request.bmRequestType = UT_READ_DEVICE;
				ask.ucr_request.bRequest = UR_GET_DESCRIPTOR;
				USETW2(ask.ucr_request.wValue, UDESC_CONFIG, 0);
				USETW(ask.ucr_request.wLength, bytes.size());
				if (::ioctl(m_fd, USB_DO_REQUEST, &ask) != 0)
					return {};
				bytes.resize(std::min<size_t>(ask.ucr_actlen, bytes.size()));
				return bytes;
			}

			int Channels(int count) override
			{
				m_channels.resize(static_cast<size_t>(count));
				m_table = std::make_unique<struct usb_fs_endpoint[]>(static_cast<size_t>(count));
				for (size_t i = 0; i < m_channels.size(); ++i)
				{
					m_table[i].ppBuffer = &m_channels[i].buffer;
					m_table[i].pLength = &m_channels[i].length;
				}
				struct usb_fs_init init{};
				init.pEndpoints = m_table.get();
				init.ep_index_max = static_cast<uint8_t>(count);
				if (::ioctl(m_fd, USB_FS_INIT, &init) == 0)
					return 0;
				const int error = errno;
				m_table.reset();
				m_channels.clear();
				return error;
			}

			int OpenChannel(int channel, uint8_t endpoint, uint32_t size) override
			{
				Channel& c = m_channels[static_cast<size_t>(channel)];
				struct usb_fs_open open{};
				open.max_bufsize = size;
				open.max_frames = 1;
				open.ep_index = static_cast<uint8_t>(channel);
				open.ep_no = endpoint;
				if (::ioctl(m_fd, USB_FS_OPEN, &open) != 0)
					return errno;
				c.bytes.resize(size);
				c.buffer = c.bytes.data();
				c.read = (endpoint & UE_DIR_IN) != 0;
				return 0;
			}

			int Submit(int channel, uint32_t length, bool clearStall) override
			{
				Channel& c = m_channels[static_cast<size_t>(channel)];
				struct usb_fs_endpoint& entry = m_table[static_cast<size_t>(channel)];
				c.length = std::min<uint32_t>(length, static_cast<uint32_t>(c.bytes.size()));
				entry.nFrames = 1;
				entry.aFrames = 0;
				entry.status = 0;
				entry.timeout = c.read ? USB_FS_TIMEOUT_NONE : 1000;
				entry.flags = static_cast<uint16_t>((c.read ? USB_FS_FLAG_SINGLE_SHORT_OK : USB_FS_FLAG_FORCE_SHORT) | (clearStall ? USB_FS_FLAG_CLEAR_STALL : 0));
				struct usb_fs_start start{};
				start.ep_index = static_cast<uint8_t>(channel);
				if (::ioctl(m_fd, USB_FS_START, &start) != 0)
					return errno;
				c.running = true;
				return 0;
			}

			uint8_t* Data(int channel) override { return m_channels[static_cast<size_t>(channel)].bytes.data(); }

			void Cancel(int channel) override
			{
				if (!m_channels[static_cast<size_t>(channel)].running)
					return;
				struct usb_fs_stop stop{};
				stop.ep_index = static_cast<uint8_t>(channel);
				(void)::ioctl(m_fd, USB_FS_STOP, &stop);
			}

			Next Collect(Ended& ended) override
			{
				struct usb_fs_complete complete{};
				if (::ioctl(m_fd, USB_FS_COMPLETE, &complete) != 0)
				{
					m_quiet = true;
					return MeansGone(errno) ? Next::Gone : Next::None;
				}
				m_quiet = false;
				if (complete.ep_index >= m_channels.size())
					return Next::None;
				Channel& c = m_channels[complete.ep_index];
				const struct usb_fs_endpoint& entry = m_table[complete.ep_index];
				c.running = false;
				ended = {};
				ended.channel = complete.ep_index;
				ended.error = entry.status;
				ended.ok = entry.status == 0;
				ended.cancelled = entry.status == kCancelled;
				ended.length = ended.ok && entry.aFrames ? std::min<uint32_t>(c.length, static_cast<uint32_t>(c.bytes.size())) : 0;
				return Next::One;
			}

			void Wait(int milliseconds) override
			{
				struct pollfd wait{};
				wait.fd = m_fd;
				wait.events = POLLIN | POLLRDNORM | POLLOUT | POLLWRNORM; // as FreeBSD's own libusb waits
				const int ready = ::poll(&wait, 1, milliseconds);
				// Woken for nothing twice in a row, or poll refused: a console that answers it in another way than
				// FreeBSD does must not make a busy loop of this.
				if (ready != 0 && m_quiet && ++m_empty > 1)
					::usleep(static_cast<useconds_t>(std::min(milliseconds, 4)) * 1000);
				else if (ready == 0 || !m_quiet)
					m_empty = 0;
			}

			int Control(uint8_t requestType, uint8_t request, uint16_t value, uint16_t index, const uint8_t* data, uint16_t length) override
			{
				std::vector<uint8_t> bytes(data, data + length);
				struct usb_ctl_request ask{};
				ask.ucr_data = bytes.data();
				ask.ucr_request.bmRequestType = requestType;
				ask.ucr_request.bRequest = request;
				USETW(ask.ucr_request.wValue, value);
				USETW(ask.ucr_request.wIndex, index);
				USETW(ask.ucr_request.wLength, length);
				return ::ioctl(m_fd, USB_DO_REQUEST, &ask) == 0 ? 0 : errno;
			}

		private:
			struct Channel
			{
				std::vector<uint8_t> bytes;
				void* buffer = nullptr;
				uint32_t length = 0;
				bool read = false;
				bool running = false;
			};
			int m_fd;
			std::string m_path;
			std::vector<Channel> m_channels; // never resized once the table points into it
			std::unique_ptr<struct usb_fs_endpoint[]> m_table;
			bool m_quiet = true; // the last look found nothing
			int m_empty = 0;
		};

		class UgenBus final : public Bus
		{
		public:
			bool List(std::vector<Node>& nodes) override
			{
				nodes.clear();
				// Asked for by name, as ps5_ugen.h does: four buses, 31 devices each (.1 is a bus's root hub).
				int error = 0;
				for (int bus = 0; bus < 4; ++bus)
					for (int address = 2; address <= 32; ++address)
					{
						Node node;
						node.path = "/dev/ugen" + std::to_string(bus) + "." + std::to_string(address);
						struct stat st{};
						if (::stat(node.path.c_str(), &st) != 0)
						{
							if (errno != ENOENT)
								error = errno;
							continue;
						}
						node.identity = static_cast<uint64_t>(st.st_ino) << 40 ^ static_cast<uint64_t>(st.st_ctim.tv_sec) << 20 ^
										static_cast<uint64_t>(st.st_ctim.tv_nsec);
						nodes.push_back(std::move(node));
					}
				errno = error;
				return !nodes.empty() || !error;
			}

			std::shared_ptr<Device> Open(const Node& node, int& error) override
			{
				const int fd = ::open(node.path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
				if (fd < 0)
				{
					error = errno;
					return {};
				}
				error = 0;
				return std::make_shared<UgenDevice>(fd, node.path);
			}
		};
	}

	Bus* SystemBus()
	{
		static UgenBus bus;
		return &bus;
	}
}
