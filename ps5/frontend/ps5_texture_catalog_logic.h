// Crux2 - the PS2 texture pack catalog: which of its packs the console can offer, and how a pack's
// link on a file host becomes the address of its archive.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
//
// The catalog (github.com/ps2ktxpak/catalog, MIT, its data included) is a hand-kept record of the
// PS2 texture packs that exist: one file a pack, with the game's serials, who made it, whether it
// is free, and where its creator put it. Crux2 reads it (ps5_texture_catalog.cpp) and offers, for a
// game of the library:
// - a free pack whose download is a file on the Internet Archive, MEGA, MediaFire or Google Drive:
//   downloaded and unpacked as the collection's packs are.
// No other pack is offered (the owner's decision, 2026-12-15): not paid ones, not ones with a
// password, not ones on other hosts (Pixeldrain, Dropbox, GitHub, a plain address) and not ones
// that need a browser. Classify still says what the console could do with each, for the log.
// A pack whose only copy is the Internet Archive collection Crux2 already offers
// (archive.org/details/pcsx2-hd-texture-packs) is not offered twice: its creators are named on the
// collection's pack instead.
//
// Nothing of PCSX2 or the console here: ps5/tests/texturepacks/catalog_test.cpp runs it on a PC.

#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace PS5TextureCatalog
{
/// One pack of the catalog: the fields Crux2 uses.
struct Entry
{
	std::string key;                    // the catalog's name for it ("sles-12345-someone")
	std::string name;                   // the pack's
	std::string game;                   // the game's title
	std::vector<std::string> serials;   // "SLUS-21376"
	std::vector<std::string> creators;  // as they name themselves
	std::string cost;                   // access.cost: "free", "paid", "free_with_ads"; empty when not known
	std::string state;                  // hosting.state: "published", "listed", "withdrawn", "withheld"
	std::string dl_url, dl_kind, dl_status, dl_password; // download.*
	std::string page;                   // the primary source's address (a forum thread, the creator's page)
	std::vector<std::string> mirrors;   // sources of kind "mirror"
};

enum class Host
{
	None,       // not an address a console can download from
	ArchiveOrg, // archive.org/details/<item> or /download/<item>/<file>
	GitHub,     // a repository, a release or one of its files
	GoogleDrive,
	Pixeldrain,
	Mega,
	MediaFire,
	Dropbox,
	Direct,     // any https address of a .zip, .7z or .rar
};

/// What Crux2 does with an entry.
struct Offer
{
	bool shown = false;        // offered at all (a withdrawn pack is not)
	bool downloadable = false; // fetched and unpacked by the console
	bool collection = false;   // its copy is the collection's: not offered on its own, its creators named there
	Host host = Host::None;
	std::string url;           // where the download starts (downloadable)
	std::string page;          // the page to show when it is not downloadable
	std::string why;           // why it is not, as a sentence's end ("its host shows ads: in a browser")
};

inline const char* HostName(Host host)
{
	switch (host)
	{
		case Host::ArchiveOrg: return "the Internet Archive";
		case Host::GitHub: return "GitHub";
		case Host::GoogleDrive: return "Google Drive";
		case Host::Pixeldrain: return "Pixeldrain";
		case Host::Mega: return "MEGA";
		case Host::MediaFire: return "MediaFire";
		case Host::Dropbox: return "Dropbox";
		case Host::Direct: return "the creator's site";
		case Host::None: break;
	}
	return "the web";
}

inline constexpr const char* COLLECTION_PAGE = "archive.org/details/pcsx2-hd-texture-packs";

namespace detail
{
inline std::string Lower(std::string_view s)
{
	std::string out(s);
	for (char& c : out)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return out;
}

inline bool EndsWithI(std::string_view s, std::string_view end)
{
	return s.size() >= end.size() && Lower(s.substr(s.size() - end.size())) == end;
}

/// The host of an https address ("drive.google.com"), small letters, "www." taken off; empty when
/// the address is not https.
inline std::string HostOf(std::string_view url)
{
	if (Lower(url.substr(0, 8)) != "https://")
		return {};
	std::string_view rest = url.substr(8);
	const size_t end = rest.find_first_of("/?#");
	std::string host = Lower(rest.substr(0, end));
	if (const size_t at = host.rfind('@'); at != std::string::npos)
		host.erase(0, at + 1);
	if (const size_t colon = host.find(':'); colon != std::string::npos)
		host.erase(colon);
	if (host.rfind("www.", 0) == 0)
		host.erase(0, 4);
	return host;
}

/// The address's path ("/file/d/abc/view"), without the query or the fragment.
inline std::string_view PathOf(std::string_view url)
{
	const size_t scheme = url.find("://");
	if (scheme == std::string_view::npos)
		return {};
	std::string_view rest = url.substr(scheme + 3);
	const size_t slash = rest.find('/');
	if (slash == std::string_view::npos)
		return "/";
	rest = rest.substr(slash);
	return rest.substr(0, rest.find_first_of("?#"));
}

/// A query's value ("id" of "...?usp=x&id=abc"), empty when none.
inline std::string QueryValue(std::string_view url, std::string_view name)
{
	size_t q = url.find('?');
	if (q == std::string_view::npos)
		return {};
	std::string_view query = url.substr(q + 1);
	query = query.substr(0, query.find('#'));
	while (!query.empty())
	{
		const size_t amp = query.find('&');
		const std::string_view pair = query.substr(0, amp);
		const size_t eq = pair.find('=');
		if (pair.substr(0, eq) == name && eq != std::string_view::npos)
			return std::string(pair.substr(eq + 1));
		if (amp == std::string_view::npos)
			break;
		query.remove_prefix(amp + 1);
	}
	return {};
}

/// The parts of a path between its slashes.
inline std::vector<std::string> Parts(std::string_view path)
{
	std::vector<std::string> parts;
	size_t i = 0;
	while (i < path.size())
	{
		while (i < path.size() && path[i] == '/')
			i++;
		const size_t end = path.find('/', i);
		if (i < path.size())
			parts.emplace_back(path.substr(i, end == std::string_view::npos ? std::string_view::npos : end - i));
		if (end == std::string_view::npos)
			break;
		i = end;
	}
	return parts;
}

inline bool IdChars(std::string_view s)
{
	return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_'; });
}
} // namespace detail

/// A file's name that is an archive Crux2 unpacks (.zip, .7z, .rar), in capitals or not.
inline bool IsArchiveName(std::string_view name)
{
	return detail::EndsWithI(name, ".zip") || detail::EndsWithI(name, ".7z") || detail::EndsWithI(name, ".rar") ||
		   detail::EndsWithI(name, ".tar") || detail::EndsWithI(name, ".tar.gz") || detail::EndsWithI(name, ".tgz") ||
		   detail::EndsWithI(name, ".tar.xz") || detail::EndsWithI(name, ".tar.bz2") || detail::EndsWithI(name, ".tar.zst");
}

/// Which host an address is on, for the downloads the console can make.
inline Host HostOf(std::string_view url)
{
	const std::string host = detail::HostOf(url);
	if (host.empty())
		return Host::None;
	if (host == "archive.org" || host == "ia800000.us.archive.org" || (host.size() > 12 && detail::EndsWithI(host, ".archive.org")))
		return Host::ArchiveOrg;
	if (host == "github.com" || host == "codeload.github.com" || host == "objects.githubusercontent.com" || host == "raw.githubusercontent.com")
		return Host::GitHub;
	if (host == "drive.google.com" || host == "drive.usercontent.google.com" || host == "docs.google.com")
		return Host::GoogleDrive;
	if (host == "pixeldrain.com")
		return Host::Pixeldrain;
	if (host == "mega.nz" || host == "mega.co.nz")
		return Host::Mega;
	if (host == "mediafire.com")
		return Host::MediaFire;
	if (host == "dropbox.com" || host == "dl.dropboxusercontent.com")
		return Host::Dropbox;
	if (IsArchiveName(detail::PathOf(url)))
		return Host::Direct;
	return Host::None;
}

// ---- the hosts' own addresses

/// A Google Drive file's id, from the forms its links take ("/file/d/<id>/view", "open?id=<id>",
/// "uc?id=<id>", "download?id=<id>"); empty for a folder or anything else.
inline std::string GoogleDriveId(std::string_view url)
{
	if (HostOf(url) != Host::GoogleDrive)
		return {};
	const std::vector<std::string> parts = detail::Parts(detail::PathOf(url));
	for (size_t i = 0; i + 1 < parts.size(); i++)
	{
		if (parts[i] == "folders")
			return {};
		if (parts[i] == "d" && i > 0 && parts[i - 1] == "file" && detail::IdChars(parts[i + 1]))
			return parts[i + 1];
	}
	const std::string id = detail::QueryValue(url, "id");
	return detail::IdChars(id) ? id : std::string();
}

/// The address Google Drive hands a file's bytes out at, past its "too large to scan" page.
inline std::string GoogleDriveDownload(std::string_view id)
{
	return "https://drive.usercontent.google.com/download?id=" + std::string(id) + "&export=download&confirm=t";
}

/// Pixeldrain's file page ("/u/<id>") as its download address; empty for a list ("/l/").
inline std::string PixeldrainDownload(std::string_view url)
{
	const std::vector<std::string> parts = detail::Parts(detail::PathOf(url));
	if (parts.size() >= 2 && (parts[0] == "u" || (parts[0] == "api" && parts.size() >= 3 && parts[1] == "file")))
	{
		const std::string& id = parts[0] == "u" ? parts[1] : parts[2];
		if (detail::IdChars(id))
			return "https://pixeldrain.com/api/file/" + id + "?download";
	}
	return {};
}

/// A Dropbox file link as the file itself (dl=1); empty for a folder.
inline std::string DropboxDownload(std::string_view url)
{
	const std::string_view path = detail::PathOf(url);
	if (path.find("/fo/") != std::string_view::npos || path.rfind("/sh/", 0) == 0)
		return {};
	std::string out(url.substr(0, url.find('#')));
	if (const size_t at = out.find("dl=0"); at != std::string::npos)
		out.replace(at, 4, "dl=1");
	else if (out.find("dl=1") == std::string::npos)
		out += (out.find('?') == std::string::npos ? "?dl=1" : "&dl=1");
	return out;
}

/// What a GitHub address points at.
struct GitHubRef
{
	std::string owner, repo;
	std::string tag;    // a release's tag ("releases/tag/<tag>"); empty: the latest release
	std::string direct; // an address that is the file itself (a release's asset, an archive, a file of the tree)
};

/// Empty owner when the address is not a repository's.
inline GitHubRef ParseGitHub(std::string_view url)
{
	GitHubRef ref;
	const std::string host = detail::HostOf(url);
	const std::vector<std::string> parts = detail::Parts(detail::PathOf(url));
	if (host == "codeload.github.com" || host == "objects.githubusercontent.com" || host == "raw.githubusercontent.com")
	{
		if (parts.size() >= 2)
		{
			ref.owner = parts[0];
			ref.repo = parts[1];
		}
		ref.direct = std::string(url);
		return ref;
	}
	if (host != "github.com" || parts.size() < 2)
		return ref;
	ref.owner = parts[0];
	ref.repo = parts[1];
	if (detail::EndsWithI(ref.repo, ".git"))
		ref.repo.resize(ref.repo.size() - 4);
	const std::string base = "https://github.com/" + ref.owner + "/" + ref.repo;
	if (parts.size() >= 5 && parts[2] == "releases" && parts[3] == "download")
		ref.direct = std::string(url.substr(0, url.find('#')));
	else if (parts.size() >= 5 && parts[2] == "releases" && parts[3] == "tag")
		ref.tag = parts[4];
	else if (parts.size() >= 4 && parts[2] == "archive")
		ref.direct = std::string(url.substr(0, url.find('#')));
	else if (parts.size() >= 5 && (parts[2] == "blob" || parts[2] == "raw") && IsArchiveName(parts.back()))
	{
		std::string rest;
		for (size_t i = 3; i < parts.size(); i++)
			rest += "/" + parts[i];
		ref.direct = base + "/raw" + rest;
	}
	return ref;
}

/// The address of a GitHub release's description: the tag's, or the latest.
inline std::string GitHubReleaseApi(const GitHubRef& ref)
{
	const std::string repo = "https://api.github.com/repos/" + ref.owner + "/" + ref.repo + "/releases/";
	return ref.tag.empty() ? repo + "latest" : repo + "tags/" + ref.tag;
}

/// The repository's files as one ZIP (a pack kept in a repository's tree, not in a release).
inline std::string GitHubTreeZip(const GitHubRef& ref)
{
	return "https://codeload.github.com/" + ref.owner + "/" + ref.repo + "/zip/HEAD";
}

/// An Internet Archive item and, when the address names one, its file ("/download/<item>/<file>").
inline std::string ArchiveOrgItem(std::string_view url, std::string* file)
{
	file->clear();
	const std::vector<std::string> parts = detail::Parts(detail::PathOf(url));
	if (parts.size() < 2 || (parts[0] != "details" && parts[0] != "download"))
		return {};
	if (parts[0] == "download" && parts.size() >= 3)
	{
		for (size_t i = 2; i < parts.size(); i++)
			*file += (i > 2 ? "/" : "") + parts[i];
	}
	return parts[1];
}

/// A file a host lists (a release's assets, an item's files).
struct Listed
{
	std::string name, url;
	uint64_t size = 0;
};

/// The pack among them: the largest archive; -1 when none is one.
inline int PickArchive(const std::vector<Listed>& files)
{
	int best = -1;
	for (size_t i = 0; i < files.size(); i++)
	{
		if (IsArchiveName(files[i].name) && (best < 0 || files[i].size > files[static_cast<size_t>(best)].size))
			best = static_cast<int>(i);
	}
	return best;
}

/// Base64, both alphabets ("+/" and MEGA's "-_"), padding optional. False on another character.
inline bool Base64Decode(std::string_view text, std::vector<uint8_t>* out)
{
	out->clear();
	uint32_t bits = 0;
	int have = 0;
	for (const char c : text)
	{
		int v;
		if (c >= 'A' && c <= 'Z') v = c - 'A';
		else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
		else if (c >= '0' && c <= '9') v = c - '0' + 52;
		else if (c == '+' || c == '-') v = 62;
		else if (c == '/' || c == '_') v = 63;
		else if (c == '=') break;
		else return false;
		bits = (bits << 6) | static_cast<uint32_t>(v);
		have += 6;
		if (have >= 8)
		{
			have -= 8;
			out->push_back(static_cast<uint8_t>(bits >> have));
		}
	}
	return true;
}

/// A MEGA file link's id and key ("https://mega.nz/file/<id>#<key>", or the older
/// "https://mega.nz/#!<id>!<key>"). False for a folder or anything else.
inline bool ParseMega(std::string_view url, std::string* id, std::string* key)
{
	if (HostOf(url) != Host::Mega)
		return false;
	const size_t hash = url.find('#');
	if (hash == std::string_view::npos)
		return false;
	const std::string_view path = detail::PathOf(url);
	std::string_view frag = url.substr(hash + 1);
	if (path.rfind("/file/", 0) == 0)
	{
		*id = std::string(path.substr(6));
		*key = std::string(frag);
	}
	else if (frag.rfind("!", 0) == 0)
	{
		frag.remove_prefix(1);
		const size_t bang = frag.find('!');
		if (bang == std::string_view::npos)
			return false;
		*id = std::string(frag.substr(0, bang));
		*key = std::string(frag.substr(bang + 1));
	}
	else
	{
		return false;
	}
	if (const size_t slash = id->find('/'); slash != std::string::npos)
		id->resize(slash);
	return id->size() == 8 && detail::IdChars(*id) && key->size() == 43 && detail::IdChars(*key);
}

/// The AES-128 key and the first counter block of a MEGA file, from its link's 256-bit key: the
/// key is the first half XOR the second; the counter, the second half's first 8 bytes and 8 zeros.
inline bool MegaKeys(std::string_view key43, uint8_t aes_key[16], uint8_t counter[16])
{
	std::vector<uint8_t> k;
	if (!Base64Decode(key43, &k) || k.size() != 32)
		return false;
	for (int i = 0; i < 16; i++)
		aes_key[i] = static_cast<uint8_t>(k[static_cast<size_t>(i)] ^ k[static_cast<size_t>(i) + 16]);
	std::memcpy(counter, k.data() + 16, 8);
	std::memset(counter + 8, 0, 8);
	return true;
}

/// MEGA's API answer to {"a":"g","g":1,"ssl":2,"p":<id>}: an error number ("-9", "[-9]") as a sentence.
inline std::string MegaError(long code)
{
	switch (code)
	{
		case -2: return "MEGA refused the request";
		case -9: return "the file is no longer on MEGA";
		case -11: return "MEGA refused access to the file";
		case -16: return "the file's MEGA account is suspended";
		case -17: return "MEGA's download allowance is used up for now: try again later";
		case -18: return "MEGA is not available for now: try again later";
		default: return "MEGA answered with error " + std::to_string(code);
	}
}

/// The download address on a MediaFire file page: its download button's link (a plain href to
/// downloadNNNN.mediafire.com, or the newer pages' base64 "data-scrambled-url"). Empty when the page
/// has none (a folder, a removed file, a page that wants a browser).
inline std::string MediaFireDirect(std::string_view html)
{
	const auto valid = [](std::string_view url) {
		const std::string host = detail::HostOf(url);
		return host.rfind("download", 0) == 0 && detail::EndsWithI(host, ".mediafire.com");
	};
	const auto attribute = [](std::string_view tag, std::string_view name) -> std::string {
		const std::string key = std::string(name) + "=\"";
		size_t at = 0;
		while ((at = tag.find(key, at)) != std::string_view::npos)
		{
			if (at == 0 || tag[at - 1] == ' ' || tag[at - 1] == '\t' || tag[at - 1] == '\n')
			{
				const size_t from = at + key.size();
				const size_t end = tag.find('"', from);
				if (end == std::string_view::npos)
					return {};
				std::string value(tag.substr(from, end - from));
				for (size_t amp = value.find("&amp;"); amp != std::string::npos; amp = value.find("&amp;", amp + 1))
					value.replace(amp, 5, "&");
				return value;
			}
			at += key.size();
		}
		return {};
	};
	// The button.
	for (size_t at = html.find("id=\"downloadButton\""); at != std::string_view::npos; at = html.find("id=\"downloadButton\"", at + 1))
	{
		const size_t open = html.rfind('<', at);
		const size_t close = html.find('>', at);
		if (open == std::string_view::npos || close == std::string_view::npos)
			break;
		const std::string_view tag = html.substr(open, close - open);
		const std::string href = attribute(tag, "href");
		if (valid(href))
			return href;
		std::vector<uint8_t> bytes;
		const std::string scrambled = attribute(tag, "data-scrambled-url");
		if (!scrambled.empty() && Base64Decode(scrambled, &bytes))
		{
			const std::string url(bytes.begin(), bytes.end());
			if (valid(url))
				return url;
		}
	}
	// Any link to the download servers.
	for (size_t at = html.find("https://download"); at != std::string_view::npos; at = html.find("https://download", at + 1))
	{
		const size_t end = html.find_first_of("\"' <>", at);
		const std::string_view url = html.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at);
		if (valid(url))
			return std::string(url);
	}
	return {};
}

// ---- the entries

/// "a, b and c".
inline std::string CreatorsText(const std::vector<std::string>& names)
{
	std::string out;
	for (size_t i = 0; i < names.size(); i++)
	{
		if (i > 0)
			out += (i + 1 == names.size()) ? " and " : ", ";
		out += names[i];
	}
	return out;
}

/// Whether one of an entry's mirrors is the collection Crux2 already offers.
inline bool InCollection(const Entry& e)
{
	return std::any_of(e.mirrors.begin(), e.mirrors.end(), [](const std::string& m) {
		return detail::Lower(m).find(COLLECTION_PAGE) != std::string::npos;
	});
}

/// The address the download of a file link starts at, for the hosts that need no page read first;
/// the link itself for those that do (MEGA, MediaFire, a GitHub release, an Internet Archive item:
/// ps5_texture_catalog.cpp asks them); empty when the console cannot download it (a folder).
inline std::string StartAddress(std::string_view url)
{
	switch (HostOf(url))
	{
		case Host::GoogleDrive:
		{
			const std::string id = GoogleDriveId(url);
			return id.empty() ? std::string() : GoogleDriveDownload(id);
		}
		case Host::Pixeldrain: return PixeldrainDownload(url);
		case Host::Dropbox: return DropboxDownload(url);
		case Host::Mega:
		{
			std::string id, key;
			return ParseMega(url, &id, &key) ? std::string(url) : std::string();
		}
		case Host::MediaFire:
		{
			const std::string_view path = detail::PathOf(url);
			return (path.rfind("/file/", 0) == 0 || path.rfind("/file_premium/", 0) == 0 || path.rfind("/download/", 0) == 0) ?
					   std::string(url.substr(0, url.find('#'))) :
					   std::string();
		}
		case Host::GitHub: return ParseGitHub(url).owner.empty() ? std::string() : std::string(url);
		case Host::ArchiveOrg:
		{
			std::string file;
			return ArchiveOrgItem(url, &file).empty() ? std::string() : std::string(url);
		}
		case Host::Direct: return std::string(url.substr(0, url.find('#')));
		case Host::None: break;
	}
	return {};
}

/// What the console could do with an entry: download it, or only point at its page (and why).
inline Offer Classify(const Entry& e)
{
	Offer o;
	if (e.state == "withdrawn" || e.state == "withheld" || e.serials.empty())
		return o; // (a pack with no serial is for no game Crux2 can name)
	if (InCollection(e))
	{
		o.collection = true;
		return o;
	}
	if (e.cost == "paid")
		return o; // (nothing a console can do with it)
	o.shown = true;
	o.page = !e.page.empty() ? e.page : e.dl_url;
	if (e.cost == "free_with_ads")
	{
		o.why = "its host shows ads before the download: in a browser";
		return o;
	}
	if (e.cost != "free")
	{
		o.why = "whether it is free is not known: from its page";
		return o;
	}
	const bool file = e.dl_status == "resolved" && e.dl_kind == "file" && !e.dl_url.empty();
	if (file && !e.dl_password.empty())
	{
		o.page = e.dl_url;
		o.why = "its archive has a password: in a browser";
		return o;
	}
	if (file)
	{
		const std::string start = StartAddress(e.dl_url);
		if (!start.empty())
		{
			o.downloadable = true;
			o.host = HostOf(e.dl_url);
			o.url = start;
			o.page = e.dl_url;
			return o;
		}
	}
	if (!e.dl_url.empty())
		o.page = e.dl_url;
	o.why = (e.dl_kind == "folder") ? "it is a folder of files: in a browser" :
			(e.dl_status == "dead" || e.dl_status == "not_found") ? "its download is gone: see its page" :
																	 "its download needs a browser";
	return o;
}

/// The hosts a catalog pack is offered from.
inline bool OfferedHost(Host host)
{
	return host == Host::ArchiveOrg || host == Host::Mega || host == Host::MediaFire || host == Host::GoogleDrive;
}

/// What Crux2 does with an entry (see the top of this file): only a pack the console downloads from
/// the Internet Archive, MEGA, MediaFire or Google Drive is offered.
inline Offer OfferFor(const Entry& e)
{
	Offer o = Classify(e);
	if (!o.downloadable || !OfferedHost(o.host))
	{
		o.shown = false;
		o.downloadable = false;
	}
	return o;
}
} // namespace PS5TextureCatalog
