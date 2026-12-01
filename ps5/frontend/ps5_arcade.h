// Crux2 - arcade games (Namco System 246/256, PCSX2x6's code in PCSX2's DEV9): the controls they start with.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0+
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.

#pragma once

namespace PS5Arcade
{
	// When a game starts (Host::OnGameChanged, on the emulation thread): for an arcade game, the JVS
	// board's controls its layout has no binding for yet get the controllers' (ps5_arcade.cpp), and a
	// gun game's GunCon 2 ports their buttons; the bindings are loaded again (the JVS ones are registered
	// only while an arcade game runs).
	void GameChanged();
} // namespace PS5Arcade
