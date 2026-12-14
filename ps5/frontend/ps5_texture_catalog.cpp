// Crux2 - the PS2 texture pack catalog: the runtime of ps5_texture_catalog.h.
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.

#include "ps5_texture_catalog.h"
#include "ps5_texture_catalog_yaml.h"
#include "ps5_texture_packs_logic.h"
#include "ps5_platform.h"

#include "Config.h"
#include "Host.h"

#include "common/Error.h"
#include "common/FileSystem.h"
#include "common/Path.h"
#include "common/YAML.h"

#include "fmt/format.h"
#include "rapidjson/document.h"

#include <curl/curl.h>
#include <zip.h>

#include <ctime>
#include <mutex>
#include <optional>
#include <sys/stat.h>

extern "C" void ps5px_log(const char* format, ...);

namespace PS5TextureCatalog
{
namespace
{
constexpr const char* CATALOG_ZIP = "https://codeload.github.com/ps2ktxpak/catalog/zip/refs/heads/main";
constexpr time_t KEPT_SECONDS = 7 * 24 * 60 * 60;
constexpr size_t MOST_BYTES = 32u << 20;      // the catalog's ZIP (about 1.5 MB now)
constexpr size_t MOST_PAGE_BYTES = 4u << 20;  // a host's page or answer

std::mutex s_mutex;
std::vector<Entry> s_entries; // what the copy held when it was last read
time_t s_read_mtime = 0;      // that copy's time

std::string ZipPath()
{
	return Path::Combine(EmuFolders::Cache, "texture-catalog.zip");
}

struct Body
{
	std::string text;
	size_t most;
};

size_t ToBody(char* data, size_t size, size_t count, void* user)
{
	Body* const body = static_cast<Body*>(user);
	if (body->text.size() + size * count > body->most)
		return 0; // (too large: curl stops)
	body->text.append(data, size * count);
	return size * count;
}

/// One request: GET, or POST with `post` (a JSON body when `json`). The status in *code; false when
/// there was no answer at all or it was too large.
bool Ask(const std::string& url, std::string* out, long* code, std::string* error, size_t most = MOST_PAGE_BYTES, const std::string* post = nullptr,
	bool json = false, bool github = false)
{
	CURL* const curl = curl_easy_init();
	if (!curl)
	{
		*error = "the download could not start";
		return false;
	}
	Body body{{}, most};
	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "Crux2 (PlayStation 5 homebrew)");
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 8L);
	curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(curl, CURLOPT_CAINFO, ps5px_ca_bundle());
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 20L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
	curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &ToBody);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
	curl_slist* headers = nullptr;
	if (json)
		headers = curl_slist_append(headers, "Content-Type: application/json");
	if (github)
		headers = curl_slist_append(headers, "Accept: application/vnd.github+json");
	if (headers)
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	if (post)
	{
		curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post->c_str());
		curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(post->size()));
	}
	const CURLcode rc = curl_easy_perform(curl);
	*code = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, code);
	curl_easy_cleanup(curl);
	if (headers)
		curl_slist_free_all(headers);
	if (rc != CURLE_OK)
	{
		*error = (rc == CURLE_WRITE_ERROR) ? std::string("the answer was too large") : fmt::format("no answer ({})", curl_easy_strerror(rc));
		return false;
	}
	*out = std::move(body.text);
	return true;
}

/// The entries of the catalog's ZIP (each "<repo>-main/data/packs/<key>.yaml").
std::vector<Entry> EntriesOf(const std::string& path, std::string* error)
{
	std::vector<Entry> entries;
	int zerr = 0;
	zip_t* const zip = zip_open(path.c_str(), ZIP_RDONLY, &zerr);
	if (!zip)
	{
		*error = "the catalog's copy is not a ZIP";
		return entries;
	}
	const zip_int64_t count = zip_get_num_entries(zip, 0);
	int unread = 0;
	for (zip_int64_t i = 0; i < count; i++)
	{
		const char* const name = zip_get_name(zip, static_cast<zip_uint64_t>(i), 0);
		if (!name)
			continue;
		const std::string_view n(name);
		const size_t at = n.find("/data/packs/");
		if (at == std::string_view::npos || n.size() < 6 || n.substr(n.size() - 5) != ".yaml" || n.find('/', at + 12) != std::string_view::npos)
			continue;
		zip_stat_t st;
		if (zip_stat_index(zip, static_cast<zip_uint64_t>(i), 0, &st) != 0 || st.size > (1u << 20))
			continue;
		std::string text(static_cast<size_t>(st.size), '\0');
		zip_file_t* const f = zip_fopen_index(zip, static_cast<zip_uint64_t>(i), 0);
		if (!f)
			continue;
		const zip_int64_t got = zip_fread(f, text.data(), st.size);
		zip_fclose(f);
		if (got != static_cast<zip_int64_t>(st.size))
			continue;
		Error yaml_error;
		std::optional<ryml::Tree> tree = ParseYAMLFromString(ryml::to_csubstr(text), ryml::csubstr(n.data(), n.size()), &yaml_error);
		Entry e;
		if (tree.has_value() && EntryFrom(tree->crootref(), &e))
			entries.push_back(std::move(e));
		else
			unread++;
	}
	zip_close(zip);
	if (unread > 0)
		ps5px_log("texture catalog: %d pack file(s) not read", unread);
	if (entries.empty())
		*error = "the catalog's copy holds no packs";
	return entries;
}

bool Fetch(std::string* error)
{
	std::string zip;
	long code = 0;
	if (!Ask(CATALOG_ZIP, &zip, &code, error, MOST_BYTES))
		return false;
	if (code != 200 || zip.size() < 4 || zip.compare(0, 2, "PK") != 0)
	{
		*error = fmt::format("GitHub's answer was not the catalog (status {})", code);
		return false;
	}
	FileSystem::CreateDirectoryPath(EmuFolders::Cache.c_str(), false);
	const std::string path = ZipPath();
	const std::string part = path + ".part";
	if (!FileSystem::WriteStringToFile(part.c_str(), zip) || !FileSystem::RenamePath(part.c_str(), path.c_str()))
	{
		*error = "the catalog could not be saved";
		return false;
	}
	ps5px_log("texture catalog: fetched (%zu bytes)", zip.size());
	return true;
}

std::string UrlPath(std::string_view path)
{
	// Each part between the slashes encoded ("sub/Pack One.zip" -> "sub/Pack%20One.zip").
	std::string out;
	size_t from = 0;
	while (from <= path.size())
	{
		const size_t slash = path.find('/', from);
		out += PS5TexturePacksLogic::EncodeForURL(path.substr(from, slash == std::string_view::npos ? std::string_view::npos : slash - from));
		if (slash == std::string_view::npos)
			break;
		out += '/';
		from = slash + 1;
	}
	return out;
}

bool ResolveMega(const std::string& link, Resolved* out)
{
	std::string id, key;
	if (!ParseMega(link, &id, &key) || !MegaKeys(key, out->key, out->counter))
	{
		out->error = "the MEGA link is not a file's";
		return false;
	}
	const std::string ask = fmt::format("[{{\"a\":\"g\",\"g\":1,\"ssl\":2,\"p\":\"{}\"}}]", id);
	std::string answer;
	long code = 0;
	if (!Ask("https://g.api.mega.co.nz/cs?id=1", &answer, &code, &out->error, MOST_PAGE_BYTES, &ask, true))
		return false;
	rapidjson::Document doc;
	doc.Parse(answer.c_str(), answer.size());
	const rapidjson::Value* item = &doc;
	if (!doc.HasParseError() && doc.IsArray() && doc.Size() > 0)
		item = &doc[0];
	if (doc.HasParseError())
	{
		out->error = fmt::format("MEGA's answer could not be read (status {})", code);
		return false;
	}
	if (item->IsInt())
	{
		out->error = MegaError(item->GetInt());
		return false;
	}
	if (!item->IsObject() || !item->HasMember("g") || !(*item)["g"].IsString())
	{
		out->error = "MEGA gave no download address";
		return false;
	}
	out->url = (*item)["g"].GetString();
	if (item->HasMember("s") && (*item)["s"].IsUint64())
		out->size = (*item)["s"].GetUint64();
	out->mega = true;
	return true;
}

bool ResolveMediaFire(const std::string& page_url, Resolved* out)
{
	std::string page;
	long code = 0;
	if (!Ask(page_url, &page, &code, &out->error))
		return false;
	out->url = MediaFireDirect(page);
	if (out->url.empty())
	{
		out->error = fmt::format("MediaFire's page has no download button (status {}): the file may be gone, or it wants a browser", code);
		return false;
	}
	return true;
}

bool ResolveGitHub(const std::string& link, Resolved* out)
{
	const GitHubRef ref = ParseGitHub(link);
	if (!ref.direct.empty())
	{
		out->url = ref.direct;
		return true;
	}
	std::string answer;
	long code = 0;
	if (!Ask(GitHubReleaseApi(ref), &answer, &code, &out->error, MOST_PAGE_BYTES, nullptr, false, true))
		return false;
	std::vector<Listed> assets;
	rapidjson::Document doc;
	doc.Parse(answer.c_str(), answer.size());
	if (code == 200 && !doc.HasParseError() && doc.IsObject() && doc.HasMember("assets") && doc["assets"].IsArray())
	{
		for (const rapidjson::Value& a : doc["assets"].GetArray())
		{
			if (!a.IsObject() || !a.HasMember("name") || !a["name"].IsString() || !a.HasMember("browser_download_url") || !a["browser_download_url"].IsString())
				continue;
			Listed l;
			l.name = a["name"].GetString();
			l.url = a["browser_download_url"].GetString();
			if (a.HasMember("size") && a["size"].IsUint64())
				l.size = a["size"].GetUint64();
			assets.push_back(std::move(l));
		}
	}
	const int pick = PickArchive(assets);
	if (pick >= 0)
	{
		out->url = assets[static_cast<size_t>(pick)].url;
		out->size = assets[static_cast<size_t>(pick)].size;
		return true;
	}
	if (!ref.tag.empty())
	{
		out->error = fmt::format("the GitHub release has no archive (status {})", code);
		return false;
	}
	// No release with an archive: the repository's own files are the pack.
	out->url = GitHubTreeZip(ref);
	return true;
}

bool ResolveArchiveOrg(const std::string& link, Resolved* out)
{
	std::string file;
	const std::string item = ArchiveOrgItem(link, &file);
	if (!file.empty())
	{
		out->url = "https://archive.org/download/" + item + "/" + file;
		return true;
	}
	std::string answer;
	long code = 0;
	if (!Ask("https://archive.org/metadata/" + PS5TexturePacksLogic::EncodeForURL(item), &answer, &code, &out->error))
		return false;
	std::vector<Listed> files;
	rapidjson::Document doc;
	doc.Parse(answer.c_str(), answer.size());
	if (!doc.HasParseError() && doc.IsObject() && doc.HasMember("files") && doc["files"].IsArray())
	{
		for (const rapidjson::Value& f : doc["files"].GetArray())
		{
			if (!f.IsObject() || !f.HasMember("name") || !f["name"].IsString())
				continue;
			Listed l;
			l.name = f["name"].GetString();
			if (f.HasMember("size") && f["size"].IsString())
				l.size = std::strtoull(f["size"].GetString(), nullptr, 10);
			files.push_back(std::move(l));
		}
	}
	const int pick = PickArchive(files);
	if (pick < 0)
	{
		out->error = fmt::format("the Internet Archive item has no archive (status {})", code);
		return false;
	}
	out->url = "https://archive.org/download/" + item + "/" + UrlPath(files[static_cast<size_t>(pick)].name);
	out->size = files[static_cast<size_t>(pick)].size;
	return true;
}
} // namespace

bool Enabled()
{
	return ::Host::GetBaseBoolSettingValue("PS5", "TextureCatalog", false);
}

bool Load(bool again, std::vector<Entry>* entries, std::string* error)
{
	const std::lock_guard lock(s_mutex);
	const std::string path = ZipPath();
	struct stat st;
	const bool have = stat(path.c_str(), &st) == 0;
	if (again || !have || time(nullptr) - st.st_mtime >= KEPT_SECONDS)
	{
		std::string why;
		if (!Fetch(&why))
		{
			ps5px_log("texture catalog: not fetched: %s%s", why.c_str(), have ? " (the copy there is used)" : "");
			if (!have)
			{
				*error = why;
				return false;
			}
		}
	}
	if (stat(path.c_str(), &st) != 0)
	{
		*error = "the catalog is not on the console";
		return false;
	}
	if (s_entries.empty() || st.st_mtime != s_read_mtime)
	{
		std::string why;
		std::vector<Entry> read = EntriesOf(path, &why);
		if (read.empty())
		{
			*error = why;
			return false;
		}
		s_entries = std::move(read);
		s_read_mtime = st.st_mtime;
		int shown = 0, downloadable = 0;
		for (const Entry& e : s_entries)
		{
			const Offer o = OfferFor(e);
			shown += o.shown;
			downloadable += o.downloadable;
		}
		ps5px_log("texture catalog: %zu packs, %d offered (%d downloadable on the console)", s_entries.size(), shown, downloadable);
	}
	*entries = s_entries;
	return true;
}

bool Resolve(const std::string& url, Resolved* out)
{
	*out = Resolved();
	bool ok = false;
	switch (HostOf(url))
	{
		case Host::Mega: ok = ResolveMega(url, out); break;
		case Host::MediaFire: ok = ResolveMediaFire(url, out); break;
		case Host::GitHub: ok = ResolveGitHub(url, out); break;
		case Host::ArchiveOrg: ok = ResolveArchiveOrg(url, out); break;
		case Host::GoogleDrive:
		case Host::Pixeldrain:
		case Host::Dropbox:
		case Host::Direct:
			out->url = url;
			ok = true;
			break;
		case Host::None: out->error = "the console cannot download from that address"; break;
	}
	// (Without a MEGA link's key, and without the query of a host's address: the log is shared.)
	const std::string from = url.substr(0, url.find('#'));
	const std::string to = out->url.substr(0, out->url.find('?'));
	ps5px_log("texture catalog: %s -> %s%s%s", from.c_str(), ok ? to.c_str() : "not had", ok ? "" : ": ", ok ? "" : out->error.c_str());
	return ok;
}
} // namespace PS5TextureCatalog
