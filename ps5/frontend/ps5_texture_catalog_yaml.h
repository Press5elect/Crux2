// Crux2 - the PS2 texture pack catalog: one pack's file (data/packs/<key>.yaml) as an Entry.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// rapidyaml, as PCSX2 reads its game database with; a header so that the title and
// ps5/tests/texturepacks/catalog_test.cpp (the catalog's own files, on a PC) take it alike.

#pragma once

#include "ps5_texture_catalog_logic.h"

#include "ryml.hpp"
#include "ryml_std.hpp"

namespace PS5TextureCatalog
{
namespace yaml
{
inline std::string Text(ryml::ConstNodeRef node, ryml::csubstr name)
{
	if (!node.readable() || !node.is_map() || !node.has_child(name))
		return {};
	const ryml::ConstNodeRef child = node[name];
	if (!child.has_val() || child.val_is_null())
		return {};
	const ryml::csubstr v = child.val();
	return std::string(v.str, v.len);
}

inline ryml::ConstNodeRef Child(ryml::ConstNodeRef node, ryml::csubstr name)
{
	if (node.readable() && node.is_map() && node.has_child(name))
		return node[name];
	return ryml::ConstNodeRef();
}
} // namespace yaml

/// An entry from a pack file's root. False when it is not a pack (no key).
inline bool EntryFrom(ryml::ConstNodeRef root, Entry* e)
{
	using namespace yaml;
	*e = Entry();
	if (!root.readable() || !root.is_map())
		return false;
	e->key = Text(root, "key");
	if (e->key.empty())
		return false;
	e->name = Text(root, "name");
	const ryml::ConstNodeRef game = Child(root, "game");
	e->game = Text(game, "title");
	if (const ryml::ConstNodeRef serials = Child(game, "serials"); serials.readable() && serials.is_seq())
	{
		for (const ryml::ConstNodeRef s : serials.children())
		{
			if (s.has_val() && !s.val_is_null())
			{
				std::string serial(s.val().str, s.val().len);
				for (char& c : serial)
					c = (c == '_') ? '-' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
				if (std::find(e->serials.begin(), e->serials.end(), serial) == e->serials.end())
					e->serials.push_back(std::move(serial));
			}
		}
	}
	if (const ryml::ConstNodeRef credits = Child(root, "credits"); credits.readable() && credits.is_seq())
	{
		for (const ryml::ConstNodeRef c : credits.children())
		{
			const std::string who = Text(c, "creator");
			if (!who.empty())
				e->creators.push_back(who);
		}
	}
	if (e->creators.empty())
	{
		// (A pack whose creator nobody has named: the names it was listed under, when it has them.)
		if (const ryml::ConstNodeRef listed = Child(root, "listed_credits"); listed.readable() && listed.is_seq())
		{
			for (const ryml::ConstNodeRef c : listed.children())
			{
				if (c.has_val() && !c.val_is_null())
					e->creators.emplace_back(c.val().str, c.val().len);
			}
		}
	}
	e->cost = Text(Child(root, "access"), "cost");
	e->state = Text(Child(root, "hosting"), "state");
	const ryml::ConstNodeRef dl = Child(root, "download");
	e->dl_url = Text(dl, "url");
	e->dl_kind = Text(dl, "kind");
	e->dl_status = Text(dl, "status");
	e->dl_password = Text(dl, "password");
	if (const ryml::ConstNodeRef sources = Child(root, "sources"); sources.readable() && sources.is_seq())
	{
		std::string first;
		for (const ryml::ConstNodeRef s : sources.children())
		{
			const std::string url = Text(s, "url");
			if (url.empty())
				continue;
			if (first.empty())
				first = url;
			if (Text(s, "primary") == "true" && e->page.empty())
				e->page = url;
			if (Text(s, "kind") == "mirror")
				e->mirrors.push_back(url);
		}
		if (e->page.empty())
			e->page = first;
	}
	return true;
}
} // namespace PS5TextureCatalog
