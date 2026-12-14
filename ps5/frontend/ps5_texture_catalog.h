// Crux2 - the PS2 texture pack catalog (ps5_texture_catalog_logic.h): fetched, read, and a pack's
// link asked for its archive's address.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The catalog is github.com/ps2ktxpak/catalog (MIT, its data included; licenses/ps2ktxpak-catalog-LICENSE.txt
// in the title folder): its repository as one ZIP of about 1.5 MB, fetched at most once a week and
// kept in cache/texture-catalog.zip, read from there (each data/packs/<key>.yaml). Only with
// [PS5] TextureCatalog on (Settings > Games and saves > Texture packs: "More texture packs").
// Everything here blocks: it is called on the texture packs' own threads.

#pragma once

#include "ps5_texture_catalog_logic.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace PS5TextureCatalog
{
/// Whether the catalog is used ([PS5] TextureCatalog, on by default).
bool Enabled();

/// The catalog's packs, from the console's copy when it is under a week old (or anew with `again`).
/// An old copy is used when a new one cannot be had. False with `error` when there is none.
bool Load(bool again, std::vector<Entry>* entries, std::string* error);

/// Where a downloadable pack's archive is, asked of its host.
struct Resolved
{
	std::string url;          // the archive's own address
	uint64_t size = 0;        // 0: not known
	bool mega = false;        // its bytes are MEGA's, encrypted with:
	uint8_t key[16] = {};
	uint8_t counter[16] = {};
	std::string error;        // why it could not be had
};
/// For an Offer's url (OfferFor): MEGA's API, MediaFire's page, a GitHub release, an Internet
/// Archive item's files are asked; the other hosts' addresses are the archive's already.
bool Resolve(const std::string& url, Resolved* out);
} // namespace PS5TextureCatalog
