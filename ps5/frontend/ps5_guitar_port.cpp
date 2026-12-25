// Crux2 - a USB guitar on a PS2 controller port while it is played (ps5_guitar_port.h).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0+
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.

#include "ps5_guitar_port.h"
#include "ps5_ui.h"

#include "Host.h"
#include "Input/InputManager.h"
#include "SIO/Pad/Pad.h"
#include "VMManager.h"

#include "common/MemorySettingsInterface.h"

#include "fmt/format.h"

#include <array>
#include <string>

extern "C" void ps5px_log(const char* format, ...);

namespace PS5GuitarPort
{
namespace
{
constexpr int NOBODY = -1;
std::array<int, 2> s_on_port = {NOBODY, NOBODY}; // the controller number on port 1 and port 2
MemorySettingsInterface s_layer;

std::string Device(int index)
{
	return fmt::format("SDL-{}", index);
}

/// A port of the player's own settings (the game's or everyone's) that has this controller.
bool MappedByHand(int index)
{
	const std::string prefix = Device(index) + "/";
	const auto lock = Host::GetSettingsLock();
	for (const SettingsInterface* si : {Host::Internal::GetBaseSettingsLayer(), Host::Internal::GetGameSettingsLayer(),
			 Host::Internal::GetInputSettingsLayer()})
	{
		for (u32 port = 0; si && port < Pad::NUM_CONTROLLER_PORTS; port++)
		{
			const std::string section = Pad::GetConfigSection(port);
			const Pad::ControllerInfo* const info = Pad::GetConfigControllerType(*si, section.c_str(), port);
			if (!info)
				continue;
			for (const InputBindingInfo& bi : info->bindings)
			{
				for (const std::string& binding : si->GetStringList(section.c_str(), bi.name))
				{
					if (binding.starts_with(prefix))
						return true;
				}
			}
		}
	}
	return false;
}

/// The layer made again from who is on which port, and taken by the emulator.
void Apply()
{
	bool any = false;
	{
		auto lock = Host::GetSettingsLock();
		s_layer.Clear();
		for (u32 port = 0; port < s_on_port.size(); port++)
		{
			if (s_on_port[port] == NOBODY)
				continue;
			any = true;
			Set(s_layer, port, InputManager::GetGenericBindingMapping(Device(s_on_port[port])));
			// The bar's whole travel is its whole range, whatever the port's sticks are set to.
			s_layer.SetFloatValue(Pad::GetConfigSection(port).c_str(), "AxisScale", 1.0f);
		}
		Host::Internal::SetOverrideSettingsLayer(any ? &s_layer : nullptr, lock);
	}
	VMManager::ApplySettings();
}

void Take(int index)
{
	if (VMManager::GetState() != VMState::Running)
		return;
	for (const int on : s_on_port)
	{
		if (on == index)
			return;
	}
	const u32 port = s_on_port[0] == NOBODY ? 0 : 1;
	if (s_on_port[port] != NOBODY || MappedByHand(index))
		return;
	s_on_port[port] = index;
	Apply();
	ps5px_log("guitar: %s is on port %u until it is unplugged or the game is closed", Device(index).c_str(), port + 1);
	PS5UI::Toast(fmt::format("The guitar is on port {}. Unplug it to use the controller again.", port + 1));
}
} // namespace

bool Set(SettingsInterface& si, uint32_t port, const InputManager::GenericInputBindingMapping& mapping)
{
	const std::string section = Pad::GetConfigSection(port);
	si.SetStringValue(section.c_str(), "Type", Pad::GetControllerInfo(Pad::ControllerType::Guitar)->name);
	// The port's stick dead zone is the whammy's on a Guitar, and any stops the bar altogether.
	si.SetFloatValue(section.c_str(), "Deadzone", 0.0f);
	return Pad::MapController(si, port, mapping);
}

// (Put off: these are called while the controllers are being read, and the bindings change here.)
void Strummed(uint32_t index)
{
	Host::RunOnCPUThread([index]() { Take(static_cast<int>(index)); });
}

void Gone(uint32_t index)
{
	Host::RunOnCPUThread([index]() {
		for (u32 port = 0; port < s_on_port.size(); port++)
		{
			if (s_on_port[port] != static_cast<int>(index))
				continue;
			s_on_port[port] = NOBODY;
			Apply();
			ps5px_log("guitar: unplugged: port %u is as set again", port + 1);
			return;
		}
	});
}

void GameClosed()
{
	Host::RunOnCPUThread([]() {
		if (s_on_port[0] == NOBODY && s_on_port[1] == NOBODY)
			return;
		s_on_port = {NOBODY, NOBODY};
		Apply();
	});
}
} // namespace PS5GuitarPort
