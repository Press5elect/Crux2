// Crux2 - arcade games (Namco System 246/256, PCSX2x6's code in PCSX2's DEV9): the controls they start with.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0+
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// An arcade game's controls are its JVS board's ([JVS] in the settings, InputManager::AddJVSBindings).
// PCSX2x6 leaves them to be bound in its Qt window; here each one a game uses gets a controller's button
// the first time the game starts, from the binding's own preset (PCSX2x6's generic mapping: a fighting
// game's punches and kicks on the face buttons, a driving game's wheel on the left stick, its pedals
// on R2 and L2), on player 1's controller for P1 and player 2's for P2. What PCSX2x6 leaves unbound or
// puts on one shared button is placed by Crux2:
//  * a coin: the touch pad's left half (Select, player 1's for slot 1, player 2's for slot 2);
//  * Service: R3; the Test switch (a DIP switch, toggled): player 1's L3.
// A binding already there, the user's or an earlier default, is left alone. A gun game's GunCon 2 ports
// (the .acgame's layer puts them in) get Crux2's GunCon buttons (PS5InputSource::SetGunCon2Defaults):
// R2 the trigger, R1 a shot off the screen (a reload), Cross the pedal, the touch pad Start and coin.
//
// None of this has run on a console when it was written.

#include "ps5_arcade.h"

#include "ps5_input_source.h"
#include "ps5_platform.h"

#include "DEV9/ACJV.h"
#include "Host.h"
#include "Input/InputManager.h"
#include "USB/USB.h"
#include "VMManager.h"

#include "common/Console.h"
#include "common/SettingsInterface.h"
#include "common/Timer.h"

#include "fmt/format.h"

#include <atomic>
#include <span>
#include <utility>
#include <string>

namespace
{
	struct Writer
	{
		SettingsInterface& si;
		InputManager::GenericInputBindingMapping pads[2];
		u32 written = 0;

		std::string Find(u32 pad, GenericInputBinding generic) const
		{
			for (const auto& [binding, name] : pads[pad])
			{
				if (binding == generic)
					return name;
			}
			return {};
		}

		void Set(const std::string& key, u32 pad, GenericInputBinding generic)
		{
			if (generic == GenericInputBinding::Unknown || si.ContainsValue(ACJV::CONFIG_SECTION, key.c_str()))
				return;
			const std::string binding = Find(pad, generic);
			if (binding.empty())
				return;
			si.SetStringValue(ACJV::CONFIG_SECTION, key.c_str(), binding.c_str());
			written++;
		}

		void Player(std::span<const InputBindingInfo> list, u32 pad)
		{
			for (const InputBindingInfo& bi : list)
			{
				const std::string_view name(bi.name);
				// InputManager::AddJVSBindings reads P*_Button1 (the System ENTER switch) and the layouts'
				// own keys, never P*_Button2..6.
				if ((name.starts_with("P1_Button") || name.starts_with("P2_Button")) && !name.ends_with("1"))
					continue;
				Set(bi.name, pad, name.ends_with("_Service") ? GenericInputBinding::R3 : bi.generic_mapping);
			}
		}

		void Layout(std::span<const InputBindingInfo> list, u32 players)
		{
			for (u32 p = 0; p < players; p++)
			{
				for (const InputBindingInfo& bi : list)
					Set(fmt::format("{}_P{}", bi.name, p + 1), p, bi.generic_mapping);
			}
		}
	};
} // namespace

namespace
{
	std::atomic<bool> s_log_window{false};
	std::atomic<double> s_log_window_opened{0.0};
} // namespace

bool PS5Arcade::LogWindow()
{
	if (!s_log_window.load(std::memory_order_relaxed))
		return false;
	return Common::Timer::ConvertValueToSeconds(Common::Timer::GetCurrentValue()) - s_log_window_opened.load(std::memory_order_relaxed) < 60.0;
}

void PS5Arcade::GameChanged()
{
	static bool s_arcade = false; // the last game was an arcade game: its JVS bindings are to go
	// (Shutting down: the game is gone, its serial with it, though the arcade game ends after this.)
	if (!VMManager::IsArcadeGameRunning() || VMManager::GetDiscSerial().empty())
	{
		if (std::exchange(s_arcade, false))
		{
			s_log_window.store(false, std::memory_order_relaxed);
			SetHostLogInfo(false);
			VMManager::ReloadInputBindings(true);
		}
		return;
	}
	if (!s_arcade)
	{
		// The emulator's info lines into the boot log for a minute (LogWindow).
		s_log_window_opened.store(Common::Timer::ConvertValueToSeconds(Common::Timer::GetCurrentValue()), std::memory_order_relaxed);
		s_log_window.store(true, std::memory_order_relaxed);
		SetHostLogInfo(true);
	}
	s_arcade = true;

	u32 written = 0;
	{
		const auto lock = Host::GetSettingsLock();
		SettingsInterface* const base = Host::Internal::GetBaseSettingsLayer();
		if (!base)
			return;

		Writer w{*base};
		w.pads[0] = InputManager::GetGenericBindingMapping("SDL-0");
		w.pads[1] = InputManager::GetGenericBindingMapping("SDL-1");

		w.Player(ACJV::GetButtonBindings(), 0);
		w.Player(ACJV::GetP2ButtonBindings(), 1);
		w.Layout(ACJV::GetFightingButtons(), 2);
		w.Layout(ACJV::GetStandardButtons(), 2);
		w.Layout(ACJV::GetRacingButtons(), 1);
		if (ACJV::GetMode() == JVS_MODE::DRIVE)
		{
			for (const InputBindingInfo& bi : ACJV::GetWheelBindings())
				w.Set(bi.name, 0, bi.generic_mapping);
		}
		for (const InputBindingInfo& bi : ACJV::GetCoinBindings())
			w.Set(bi.name, bi.bind_index == 0 ? 0 : 1, GenericInputBinding::Select);
		const std::span<const InputBindingInfo> dips = ACJV::GetDIPSwitchBindings();
		if (!dips.empty())
			w.Set(dips[0].name, 0, GenericInputBinding::L3); // the Test switch
		written = w.written;

		// A gun game's GunCon 2 ports (the game's layer plugs them in): their buttons, where none are set.
		const SettingsInterface* const layered = Host::GetSettingsInterface();
		for (u32 port = 0; port < 2; port++)
		{
			if (layered && USB::GetConfigDevice(*layered, port) == "guncon2")
			{
				const std::string section = USB::GetConfigSection(static_cast<int>(port));
				const std::string key = USB::GetConfigSubKey("guncon2", "Trigger");
				if (!base->ContainsValue(section.c_str(), key.c_str()))
				{
					// (two guns: the second port's is player 2's; the base settings may hold no GunCon at all)
					const bool two = port == 1 && USB::GetConfigDevice(*layered, 0) == "guncon2";
					PS5InputSource::SetGunCon2Defaults(*base, port, two ? 1 : 0);
					written++;
				}
			}
		}
		if (written)
			base->Save();
	}

	ps5px_log("arcade: %s, JVS mode %d%s", VMManager::GetDiscSerial().c_str(), static_cast<int>(ACJV::GetMode()),
		written ? fmt::format(", {} control(s) given their defaults", written).c_str() : "");
	// Always: the JVS bindings are registered only while an arcade game runs (InputManager::AddJVSBindings).
	VMManager::ReloadInputBindings(true);
}
