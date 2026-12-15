// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
// Crux2 - the texture pack catalog on a PC: which packs are offered and how each host's link becomes
// a download (ps5_texture_catalog_logic.h), AES-128 in counter mode against FIPS-197 and SP 800-38A
// (ps5_aes128.h), and, built with rapidyaml (CRUX2_CATALOG_YAML), the catalog's pack files read.
//
//   catalog_test                        the logic and AES
//   catalog_test <packs folder> <tsv>   also every file of a catalog's data/packs, against what
//                                        Python's yaml read from them (one line a file:
//                                        key, serials, creators, cost, state, url, kind, status, page,
//                                        mirrors, joined by tabs, lists by "|")
#include "ps5_aes128.h"
#include "ps5_texture_catalog_logic.h"
#ifdef CRUX2_CATALOG_YAML
#include "ps5_texture_catalog_yaml.h"
#include <dirent.h>
#include <fstream>
#include <map>
#include <sstream>
#endif

#include <cstdio>
#include <string>

static int g_failed = 0, g_checks = 0;
#define EXPECT(c, what) do { g_checks++; if (!(c)) { g_failed++; std::printf("FAILED: %s (line %d)\n", what, __LINE__); } } while (0)

using namespace PS5TextureCatalog;

static std::string Hex(const uint8_t* p, size_t n)
{
	std::string s;
	char b[3];
	for (size_t i = 0; i < n; i++)
	{
		std::snprintf(b, sizeof(b), "%02x", p[i]);
		s += b;
	}
	return s;
}

static void Bytes(const char* hex, uint8_t* out)
{
	for (size_t i = 0; hex[i * 2]; i++)
	{
		unsigned v;
		std::sscanf(hex + i * 2, "%2x", &v);
		out[i] = static_cast<uint8_t>(v);
	}
}

static void TestAes()
{
	// FIPS-197 appendix C.1.
	uint8_t key[16], block[16];
	Bytes("000102030405060708090a0b0c0d0e0f", key);
	Bytes("00112233445566778899aabbccddeeff", block);
	PS5Aes128::Cipher(key).Encrypt(block);
	EXPECT(Hex(block, 16) == "69c4e0d86a7b0430d8cdb78070b4c55a", "AES-128: FIPS-197's example");
	// SP 800-38A F.5.1, CTR-AES128: four blocks, handed over in uneven pieces.
	Bytes("2b7e151628aed2a6abf7158809cf4f3c", key);
	uint8_t counter[16];
	Bytes("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff", counter);
	uint8_t text[64];
	Bytes("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710", text);
	PS5Aes128::Ctr ctr(key, counter);
	ctr.Apply(text, 5);
	ctr.Apply(text + 5, 27);
	ctr.Apply(text + 32, 1);
	ctr.Apply(text + 33, 31);
	EXPECT(Hex(text, 64) == "874d6191b620e3261bef6864990db6ce9806f66b7970fdff8617187bb9fffdff5ae4df3edbd5d35e5b4f09020db03eab1e031dda2fbe03d1792170a0f3009cee",
		"AES-128 CTR: SP 800-38A's example, in pieces");
	// The counter carries over a byte's end (MEGA's counter starts at 8 zero bytes and counts up).
	Bytes("000000000000000000000000000000ff", counter);
	uint8_t a[32] = {}, b[32] = {};
	PS5Aes128::Ctr whole(key, counter);
	whole.Apply(a, 32);
	uint8_t second[16];
	Bytes("00000000000000000000000000000100", second);
	PS5Aes128::Ctr next(key, second);
	next.Apply(b + 16, 16);
	EXPECT(Hex(a + 16, 16) == Hex(b + 16, 16), "the counter's carry");
}

static void TestHosts()
{
	EXPECT(HostOf("https://drive.google.com/file/d/1G_FlX3Wi721zDuEZq5kQtZMnmCTqiQh1/view") == Host::GoogleDrive, "Google Drive");
	EXPECT(HostOf("https://www.mediafire.com/file/abc/x.zip/file") == Host::MediaFire, "MediaFire, with www.");
	EXPECT(HostOf("https://mega.nz/file/EAcESKZA#t_ewOEiDUC5WdomGhIhpxQLOpSB7phnXkAA3Tqu-spI") == Host::Mega, "MEGA");
	EXPECT(HostOf("https://example.org/packs/Some%20Pack.7z") == Host::Direct, "an archive's own address");
	EXPECT(HostOf("https://example.org/packs/") == Host::None && HostOf("http://example.org/a.zip") == Host::None, "a page, or not https");
	EXPECT(HostOf("https://1drv.ms/u/c/x/y") == Host::None, "a host that needs a browser");

	const std::string want = "https://drive.usercontent.google.com/download?id=1G_FlX3Wi721zDuEZq5kQtZMnmCTqiQh1&export=download&confirm=t";
	for (const char* url : {"https://drive.google.com/file/d/1G_FlX3Wi721zDuEZq5kQtZMnmCTqiQh1/view?usp=sharing",
			 "https://drive.google.com/u/0/uc?id=1G_FlX3Wi721zDuEZq5kQtZMnmCTqiQh1&export=download",
			 "https://drive.google.com/open?id=1G_FlX3Wi721zDuEZq5kQtZMnmCTqiQh1",
			 "https://drive.usercontent.google.com/download?id=1G_FlX3Wi721zDuEZq5kQtZMnmCTqiQh1&export=download&authuser=0"})
		EXPECT(StartAddress(url) == want, url);
	EXPECT(StartAddress("https://drive.google.com/drive/folders/1abcdefghijklmnopqrstuvwxyz").empty(), "a Drive folder: not downloadable");
	EXPECT(StartAddress("https://pixeldrain.com/u/VYbosyNJ") == "https://pixeldrain.com/api/file/VYbosyNJ?download", "Pixeldrain");
	EXPECT(StartAddress("https://pixeldrain.com/l/abc123").empty(), "a Pixeldrain list");
	EXPECT(StartAddress("https://dropbox.com/scl/fi/hbg/SLES-53393.rar?rlkey=w0s&dl=0") == "https://dropbox.com/scl/fi/hbg/SLES-53393.rar?rlkey=w0s&dl=1", "Dropbox: dl=1");
	EXPECT(StartAddress("https://www.dropbox.com/scl/fo/abc/x?dl=0").empty(), "a Dropbox folder");
	EXPECT(StartAddress("https://www.mediafire.com/folder/k8yncbpnlckw3/x#2ie0").empty(), "a MediaFire folder");
	EXPECT(StartAddress("https://www.mediafire.com/file/y8zw7/pack.zip/file") == "https://www.mediafire.com/file/y8zw7/pack.zip/file", "a MediaFire file: its page, read first");
	EXPECT(StartAddress("https://mega.nz/folder/abcdefgh#xyz").empty(), "a MEGA folder");

	std::string id, key;
	EXPECT(ParseMega("https://mega.nz/file/EAcESKZA#t_ewOEiDUC5WdomGhIhpxQLOpSB7phnXkAA3Tqu-spI", &id, &key) && id == "EAcESKZA" &&
			   key == "t_ewOEiDUC5WdomGhIhpxQLOpSB7phnXkAA3Tqu-spI",
		"a MEGA file link");
	EXPECT(ParseMega("https://mega.nz/#!EAcESKZA!t_ewOEiDUC5WdomGhIhpxQLOpSB7phnXkAA3Tqu-spI", &id, &key) && id == "EAcESKZA", "the older MEGA link");
	EXPECT(!ParseMega("https://mega.nz/file/EAcESKZA#short", &id, &key), "a key that is not 256 bits");
	// The key: the halves XORed; the counter: the second half's first 8 bytes. (A key of bytes 0..31.)
	std::string k43;
	{
		std::vector<uint8_t> raw(32);
		for (int i = 0; i < 32; i++)
			raw[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
		static const char* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
		uint32_t bits = 0;
		int have = 0;
		for (uint8_t v : raw)
		{
			bits = (bits << 8) | v;
			have += 8;
			while (have >= 6)
			{
				have -= 6;
				k43 += abc[(bits >> have) & 63];
			}
		}
		if (have > 0)
			k43 += abc[(bits << (6 - have)) & 63];
	}
	uint8_t aes[16], ctr[16];
	EXPECT(k43.size() == 43 && MegaKeys(k43, aes, ctr), "a 43-character key decodes");
	EXPECT(Hex(aes, 16) == "10101010101010101010101010101010" && Hex(ctr, 16) == "10111213141516170000000000000000", "MEGA's key and counter");
	EXPECT(MegaError(-9).find("no longer") != std::string::npos && MegaError(-99).find("-99") != std::string::npos, "MEGA's errors");

	GitHubRef g = ParseGitHub("https://github.com/Blakeline/XboxTexturePack.TheWarriors/releases/tag/release");
	EXPECT(g.owner == "Blakeline" && g.repo == "XboxTexturePack.TheWarriors" && g.tag == "release" && g.direct.empty(), "a release's tag");
	EXPECT(GitHubReleaseApi(g) == "https://api.github.com/repos/Blakeline/XboxTexturePack.TheWarriors/releases/tags/release", "its description");
	g = ParseGitHub("https://github.com/a/b");
	EXPECT(g.owner == "a" && g.tag.empty() && GitHubReleaseApi(g) == "https://api.github.com/repos/a/b/releases/latest" &&
			   GitHubTreeZip(g) == "https://codeload.github.com/a/b/zip/HEAD",
		"a repository: its latest release, else its files");
	EXPECT(ParseGitHub("https://github.com/a/b/releases/download/v1/SLUS-21812.zip").direct == "https://github.com/a/b/releases/download/v1/SLUS-21812.zip", "an asset");
	EXPECT(ParseGitHub("https://github.com/a/b/blob/main/packs/x.7z").direct == "https://github.com/a/b/raw/main/packs/x.7z", "a file of the tree");
	EXPECT(ParseGitHub("https://gitlab.com/a/b").owner.empty(), "not GitHub");

	std::string file;
	EXPECT(ArchiveOrgItem("https://archive.org/details/the-lords-of-the-rings-texture-pack", &file) == "the-lords-of-the-rings-texture-pack" && file.empty(), "an item");
	EXPECT(ArchiveOrgItem("https://archive.org/download/item/sub/Pack%20One.zip", &file) == "item" && file == "sub/Pack%20One.zip", "an item's file");
	EXPECT(PickArchive({{"a.txt", "", 9}, {"b.zip", "", 5}, {"c.7z", "", 7}, {"d.torrent", "", 99}}) == 2, "the largest archive");
	EXPECT(PickArchive({{"a.txt", "", 9}}) == -1, "no archive");

	EXPECT(MediaFireDirect("<a class=\"input popsok\" aria-label=\"Download file\" href=\"https://download2390.mediafire.com/ab/cd/pack.zip\" id=\"downloadButton\">") ==
			   "https://download2390.mediafire.com/ab/cd/pack.zip",
		"MediaFire's button");
	// "https://download1.mediafire.com/x/y.zip" in base64.
	EXPECT(MediaFireDirect("<a href=\"javascript:void(0)\" id=\"downloadButton\" data-scrambled-url=\"aHR0cHM6Ly9kb3dubG9hZDEubWVkaWFmaXJlLmNvbS94L3kuemlw\">") ==
			   "https://download1.mediafire.com/x/y.zip",
		"the newer page's scrambled address");
	EXPECT(MediaFireDirect("<a id=\"downloadButton\" href=\"https://evil.example/x.zip\">").empty(), "a link elsewhere is not taken");
	EXPECT(MediaFireDirect("<html>Removed</html>").empty(), "a page with none");
	EXPECT(CreatorsText({"a"}) == "a" && CreatorsText({"a", "b", "c"}) == "a, b and c", "creators as a sentence");
}

static void TestOffers()
{
	Entry e;
	e.key = "k";
	e.serials = {"SLUS-21376"};
	e.creators = {"someone"};
	e.state = "published";
	e.cost = "free";
	e.dl_status = "resolved";
	e.dl_kind = "file";
	e.dl_url = "https://drive.google.com/file/d/1MSaqS-_Ua5DQ32sKWIb6qkUpPK7hX8kU/view";
	e.page = "https://gbatemp.net/threads/x";
	Offer o = OfferFor(e);
	EXPECT(o.shown && o.downloadable && o.host == Host::GoogleDrive && o.url.rfind("https://drive.usercontent.google.com/", 0) == 0, "a free file on Drive");
	{
		// The hosts offered (the owner's decision, 2026-12-15): the Internet Archive, MEGA, MediaFire, Google Drive.
		Entry h = e;
		h.dl_url = "https://mega.nz/file/EAcESKZA#t_ewOEiDUC5WdomGhIhpxQLOpSB7phnXkAA3Tqu-spI";
		EXPECT(OfferFor(h).shown && OfferFor(h).downloadable, "a free file on MEGA: offered");
		h.dl_url = "https://www.mediafire.com/file/y8zw7/pack.zip/file";
		EXPECT(OfferFor(h).shown && OfferFor(h).downloadable, "a free file on MediaFire: offered");
		h.dl_url = "https://pixeldrain.com/u/VYbosyNJ";
		EXPECT(!OfferFor(h).shown && !OfferFor(h).downloadable, "a free file on Pixeldrain: not offered");
		h.dl_url = "https://dropbox.com/scl/fi/hbg/x.rar?rlkey=w0s&dl=0";
		EXPECT(!OfferFor(h).shown, "a free file on Dropbox: not offered");
	}
	Entry p = e;
	p.cost = "paid";
	o = OfferFor(p);
	EXPECT(!o.shown && !o.downloadable && !o.collection, "a paid pack: not offered");
	p = e;
	p.cost.clear();
	EXPECT(!OfferFor(p).downloadable, "a pack not known to be free is not downloaded");
	p = e;
	p.dl_password = "secret";
	EXPECT(!OfferFor(p).shown && !OfferFor(p).downloadable && OfferFor(p).why.find("password") != std::string::npos, "an archive with a password: not offered");
	p = e;
	p.dl_kind = "folder";
	p.dl_url = "https://drive.google.com/drive/folders/abc";
	o = OfferFor(p);
	EXPECT(!o.shown && !o.downloadable && o.page == p.dl_url && o.why.find("folder") != std::string::npos, "a folder: not offered");
	p = e;
	p.state = "withdrawn";
	EXPECT(!OfferFor(p).shown, "a withdrawn pack");
	p = e;
	p.serials.clear();
	EXPECT(!OfferFor(p).shown, "a pack for no serial");
	p = e;
	p.mirrors = {"https://archive.org/details/pcsx2-hd-texture-packs"};
	o = OfferFor(p);
	EXPECT(o.collection && !o.shown, "a pack the collection has: named there, not offered twice");
	p = e;
	p.dl_url = "https://1drv.ms/u/c/f4/ERKy?e=F";
	o = OfferFor(p);
	EXPECT(!o.shown && !o.downloadable && o.page == p.dl_url, "a host that needs a browser: not offered");
}

#ifdef CRUX2_CATALOG_YAML
static bool ReadEntry(const std::string& text, Entry* e)
{
	ryml::Tree tree = ryml::parse_in_arena(ryml::to_csubstr(text));
	return EntryFrom(tree.rootref(), e);
}

static std::string Join(const std::vector<std::string>& v)
{
	std::string s;
	for (size_t i = 0; i < v.size(); i++)
		s += (i ? "|" : "") + v[i];
	return s;
}

static void TestYaml()
{
	Entry e;
	EXPECT(ReadEntry("key: game-a\nname: 'Game: HD'\ngame:\n  title: Game\n  serials:\n  - SLUS-21376\n  - SLES_53886\n"
					 "credits:\n- creator: a\n- creator: 'b c'\nsources:\n- kind: forum_thread\n  url: https://forum/x\n  primary: true\n"
					 "- kind: mirror\n  url: https://archive.org/details/pcsx2-hd-texture-packs\naccess:\n  cost: free\nhosting:\n  state: published\n"
					 "download:\n  status: resolved\n  url: https://mega.nz/file/EAcESKZA#t_ewOEiDUC5WdomGhIhpxQLOpSB7phnXkAA3Tqu-spI\n  kind: file\n",
				   &e),
		"a pack's file");
	EXPECT(e.key == "game-a" && e.name == "Game: HD" && e.game == "Game", "its names");
	EXPECT(Join(e.serials) == "SLUS-21376|SLES-53886", "its serials, as PCSX2 writes them");
	EXPECT(Join(e.creators) == "a|b c" && e.cost == "free" && e.state == "published", "its creators, cost and state");
	EXPECT(e.page == "https://forum/x" && e.mirrors.size() == 1 && e.dl_kind == "file" && e.dl_url.find("mega.nz") != std::string::npos, "its sources and download");
	EXPECT(ReadEntry("key: x\ngame:\n  title: Y\ncredits: []\nlisted_credits:\n- moataz\naccess: {cost: paid}\nsources: []\n", &e) &&
			   Join(e.creators) == "moataz" && e.cost == "paid" && e.serials.empty() && e.page.empty(),
		"an unnamed creator's listed name, a flow map, no serials");
	EXPECT(!ReadEntry("name: no key\n", &e) && !ReadEntry("- a list\n", &e), "not a pack");
}

static void TestCatalog(const char* folder, const char* tsv)
{
	std::map<std::string, std::string> want;
	std::ifstream in(tsv);
	std::string line;
	while (std::getline(in, line))
		want[line.substr(0, line.find('\t'))] = line;
	DIR* dir = opendir(folder);
	EXPECT(dir != nullptr, "the catalog's folder");
	if (dir == nullptr)
		return;
	int files = 0, same = 0, shown = 0, downloadable = 0, collection = 0;
	while (dirent* d = readdir(dir))
	{
		const std::string name = d->d_name;
		if (name.size() < 6 || name.substr(name.size() - 5) != ".yaml")
			continue;
		std::ifstream f(std::string(folder) + "/" + name);
		std::stringstream text;
		text << f.rdbuf();
		Entry e;
		if (!ReadEntry(text.str(), &e))
		{
			std::printf("FAILED: %s not read\n", name.c_str());
			g_failed++;
			continue;
		}
		files++;
		const std::string got = e.key + "\t" + Join(e.serials) + "\t" + Join(e.creators) + "\t" + e.cost + "\t" + e.state + "\t" + e.dl_url + "\t" + e.dl_kind +
								"\t" + e.dl_status + "\t" + e.page + "\t" + Join(e.mirrors);
		if (want[e.key] == got)
			same++;
		else if (same + 10 > files)
			std::printf("differs: %s\n  got  %s\n  want %s\n", name.c_str(), got.c_str(), want[e.key].c_str());
		const Offer o = OfferFor(e);
		shown += o.shown;
		downloadable += o.downloadable;
		collection += o.collection;
	}
	closedir(dir);
	g_checks++;
	if (same != files || files != static_cast<int>(want.size()))
	{
		g_failed++;
		std::printf("FAILED: %d of %d files read as Python reads them (%zu expected)\n", same, files, want.size());
	}
	std::printf("catalog: %d packs: %d offered (%d downloadable on the console), %d the collection has\n", files, shown, downloadable, collection);
}
#endif

int main(int argc, char** argv)
{
	TestAes();
	TestHosts();
	TestOffers();
#ifdef CRUX2_CATALOG_YAML
	TestYaml();
	if (argc >= 3)
		TestCatalog(argv[1], argv[2]);
#else
	(void)argc;
	(void)argv;
#endif
	std::printf("catalog: %d of %d checks passed\n", g_checks - g_failed, g_checks);
	return g_failed == 0 ? 0 : 1;
}
