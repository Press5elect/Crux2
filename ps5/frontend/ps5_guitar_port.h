// Crux2 - a USB guitar on a PS2 controller port while it is played (ps5_guitar_port.cpp).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0+
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The first strum in a running game puts the guitar on a port as PCSX2's Guitar: port 1, or port 2
// for a second guitar. It lasts until the guitar is unplugged or the game closed, in a settings layer
// of its own: nothing of it is saved, and the port is then what the settings say again. A guitar
// left plugged in and not touched changes nothing. A guitar the player has mapped to a port
// themselves is left alone.
//
// All on the emulation thread.

#pragma once

#include "Input/InputManager.h"

#include <cstdint>

class SettingsInterface;

namespace PS5GuitarPort
{
/// The guitar of this controller number (SDL-<index>) was strummed.
void Strummed(uint32_t index);
/// It was unplugged.
void Gone(uint32_t index);
/// The game was closed.
void GameClosed();

/// Makes this port a Guitar with these bindings, in `si`.
bool Set(SettingsInterface& si, uint32_t port, const InputManager::GenericInputBindingMapping& mapping);
} // namespace PS5GuitarPort
