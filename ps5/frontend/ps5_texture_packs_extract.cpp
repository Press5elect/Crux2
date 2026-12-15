// Crux2 - HD texture packs: an archive unpacked as it comes (ps5_texture_packs_extract.h).
// SPDX-FileCopyrightText: 2026 Press5elect
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.

#include "ps5_texture_packs_extract.h"
#include "ps5_texture_packs_logic.h"
#include "ps5_broker.h"

#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <memory>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace PS5TexturePacksExtract
{
namespace
{
struct Source
{
	const Read* read;
	std::vector<char> buffer;
	std::vector<char> head; // the first bytes, read to see what the archive is: given first
	bool failed = false;    // the download failed or was stopped (never a whole archive then)
};

la_ssize_t ReadCallback(struct archive*, void* data, const void** block)
{
	Source* const source = static_cast<Source*>(data);
	if (!source->head.empty())
	{
		source->buffer.swap(source->head);
		source->head.clear();
		*block = source->buffer.data();
		const la_ssize_t n = static_cast<la_ssize_t>(source->buffer.size());
		source->buffer.resize(1 << 20);
		return n;
	}
	const long got = (*source->read)(source->buffer.data(), source->buffer.size());
	*block = source->buffer.data();
	if (got < 0)
	{
		source->failed = true;
		return ARCHIVE_FATAL;
	}
	return static_cast<la_ssize_t>(got);
}

// 7z keeps its index at the end of the archive: libarchive reads it only from a file it can seek in.
constexpr char SEVEN_ZIP[6] = {'7', 'z', '\xBC', '\xAF', '\x27', '\x1C'};

void Support(struct archive* a)
{
	archive_read_support_format_rar(a);
	archive_read_support_format_rar5(a);
	archive_read_support_format_zip(a);
	archive_read_support_format_7zip(a);
	// (A pack may be a tar, compressed as a whole: .tar.gz, .tar.xz, .tar.bz2, .tar.zst.)
	archive_read_support_format_tar(a);
	archive_read_support_filter_none(a);
#if defined(__PROSPERO__) || defined(CRUX2_ARCHIVE_CODECS)
	// (The console's libarchive has zlib, liblzma, bzip2 and zstd: ps5/tools/build-deps.sh.)
	archive_read_support_filter_gzip(a);
	archive_read_support_filter_xz(a);
	archive_read_support_filter_lzma(a);
	archive_read_support_filter_bzip2(a);
	archive_read_support_filter_zstd(a);
#endif
}

bool WriteAll(int fd, const void* data, size_t size)
{
	const char* p = static_cast<const char*>(data);
	while (size > 0)
	{
		const ssize_t n = write(fd, p, size);
		if (n < 0)
		{
			if (errno == EINTR)
				continue;
			return false;
		}
		p += n;
		size -= static_cast<size_t>(n);
	}
	return true;
}
} // namespace

bool MakeFolders(const std::string& path)
{
	std::string so_far;
	for (size_t i = 0; i <= path.size(); i++)
	{
		if (i == path.size() || path[i] == '/')
		{
			if (!so_far.empty() && so_far != "/")
			{
				struct stat st;
				if (stat(so_far.c_str(), &st) != 0)
				{
					if (mkdir(so_far.c_str(), 0777) != 0 && errno != EEXIST)
						return false;
					(void)chmod(so_far.c_str(), 0777);
				}
				else if (!S_ISDIR(st.st_mode))
				{
					return false;
				}
			}
		}
		if (i < path.size())
			so_far.push_back(path[i]);
	}
	return true;
}

Result Extract(const Read& read, const std::string& root, const std::vector<std::string>& serials, const std::function<bool()>& stop,
	PS5Broker::Session* broker)
{
	const bool brokered = broker != nullptr && PS5Broker::Wanted(root + "/x");
	Result result;

	// The first bytes: what the archive is.
	Source source{&read, std::vector<char>(1 << 20), {}, false};
	source.head.resize(1 << 20);
	size_t have = 0;
	while (have < sizeof(SEVEN_ZIP))
	{
		const long got = read(source.head.data() + have, source.head.size() - have);
		if (got < 0)
		{
			result.error = (stop && stop()) ? "stopped" : "the download failed at its start";
			return result;
		}
		if (got == 0)
			break;
		have += static_cast<size_t>(got);
	}
	source.head.resize(have);
	const bool seven = have >= sizeof(SEVEN_ZIP) && std::memcmp(source.head.data(), SEVEN_ZIP, sizeof(SEVEN_ZIP)) == 0;

	struct archive* a = archive_read_new();
	Support(a);
	std::string spool; // a 7z archive, downloaded whole first (deleted when unpacked)
	if (seven)
	{
		spool = root + "/.crux2-download.7z";
		if (!MakeFolders(root))
		{
			result.error = "a folder could not be made: " + root + " (" + std::strerror(errno) + ")";
			archive_read_free(a);
			return result;
		}
		std::unique_ptr<PS5Broker::File> through;
		if (brokered)
		{
			std::string why;
			through = broker->Create(spool, &why);
		}
		const int fd = through ? -1 : open(spool.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
		bool ok = through || fd >= 0;
		if (!ok)
			result.error = "the archive could not be kept to be unpacked: " + spool + " (" + std::strerror(errno) + ")";
		std::vector<char>& block = source.head; // (the first bytes, then the rest)
		long got = static_cast<long>(block.size());
		block.resize(1 << 20);
		while (ok && got > 0)
		{
			if (through ? !through->Write(block.data(), static_cast<size_t>(got)) : !WriteAll(fd, block.data(), static_cast<size_t>(got)))
			{
				result.error = "the archive could not be kept to be unpacked: " + spool + " (" + std::strerror(errno) + ")";
				ok = false;
				break;
			}
			got = read(block.data(), block.size());
		}
		if (ok && got < 0)
		{
			result.error = (stop && stop()) ? "stopped" : "the download failed";
			ok = false;
		}
		if (through)
		{
			std::string why;
			if (!through->Finish(&why) && ok)
			{
				result.error = "the archive could not be kept to be unpacked: " + spool + " (" + why + ")";
				ok = false;
			}
		}
		else if (fd >= 0)
		{
			close(fd);
		}
		if (!ok || archive_read_open_filename(a, spool.c_str(), 1 << 20) != ARCHIVE_OK)
		{
			if (ok)
				result.error = archive_error_string(a) ? archive_error_string(a) : "the archive could not be opened";
			archive_read_free(a);
			unlink(spool.c_str());
			return result;
		}
	}
	else if (archive_read_open(a, &source, nullptr, ReadCallback, nullptr) != ARCHIVE_OK)
	{
		result.error = archive_error_string(a) ? archive_error_string(a) : "the archive could not be opened";
		archive_read_free(a);
		return result;
	}

	std::vector<char> block(1 << 20);
	for (;;)
	{
		if (stop && stop())
		{
			result.error = "stopped";
			break;
		}
		struct archive_entry* entry = nullptr;
		const int rc = archive_read_next_header(a, &entry);
		if (rc == ARCHIVE_EOF)
		{
			result.ok = true;
			break;
		}
		if (rc < ARCHIVE_WARN)
		{
			result.error = archive_error_string(a) ? archive_error_string(a) : "the archive could not be read";
			break;
		}
		const char* name = archive_entry_pathname(entry);
		const std::string target = (archive_entry_filetype(entry) == AE_IFREG && name) ? PS5TexturePacksLogic::EntryTarget(name, serials) : std::string();
		if (target.empty())
		{
			result.skipped++;
			archive_read_data_skip(a);
			continue;
		}
		const std::string path = root + "/" + target;
		const std::string folder = path.substr(0, path.rfind('/'));
		if (!MakeFolders(folder))
		{
			result.error = "a folder could not be made: " + folder + " (" + std::strerror(errno) + ")";
			break;
		}
		const std::string partial = path + ".partial";
		// Through the write broker when it takes the file; else (or when it can't) by the title.
		std::unique_ptr<PS5Broker::File> through;
		if (brokered)
		{
			std::string why;
			through = broker->Create(partial, &why); // (null: it said why in the boot log)
		}
		const int fd = through ? -1 : open(partial.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
		if (!through && fd < 0)
		{
			result.error = "a file could not be written: " + path + " (" + std::strerror(errno) + ")";
			break;
		}
		bool failed = false, stopped = false;
		for (;;)
		{
			const la_ssize_t n = archive_read_data(a, block.data(), block.size());
			if (n == 0)
				break;
			if (n < 0)
			{
				result.error = archive_error_string(a) ? archive_error_string(a) : "the archive could not be read";
				failed = true;
				break;
			}
			if (through ? !through->Write(block.data(), static_cast<size_t>(n)) : !WriteAll(fd, block.data(), static_cast<size_t>(n)))
			{
				result.error = "a file could not be written: " + path + " (" + std::strerror(errno) + ")";
				failed = true;
				break;
			}
			result.bytes += static_cast<uint64_t>(n);
			if (stop && stop())
			{
				stopped = true;
				break;
			}
		}
		if (through)
		{
			std::string why;
			if (!through->Finish(&why) && !failed && !stopped)
			{
				result.error = "a file could not be written: " + path + " (" + why + ")";
				failed = true;
			}
			through.reset();
		}
		else
		{
			close(fd);
		}
		if (failed || stopped)
		{
			unlink(partial.c_str());
			if (stopped)
				result.error = "stopped";
			break;
		}
		// exFAT can keep the old file when a rename lands on it: the old one is moved aside first, and
		// put back if the new one cannot be named.
		const std::string aside = path + ".old";
		unlink(aside.c_str()); // a leftover of an earlier run
		const bool moved = rename(path.c_str(), aside.c_str()) == 0;
		if (!moved && errno != ENOENT)
		{
			result.error = "a file could not be put in place: " + path + " (" + std::strerror(errno) + ")";
			unlink(partial.c_str());
			break;
		}
		if (rename(partial.c_str(), path.c_str()) != 0)
		{
			result.error = "a file could not be put in place: " + path + " (" + std::strerror(errno) + ")";
			if (moved)
				(void)rename(aside.c_str(), path.c_str());
			unlink(partial.c_str());
			break;
		}
		if (moved)
			unlink(aside.c_str());
		(void)chmod(path.c_str(), 0666);
		result.files++;
		if (const std::string serial = target.substr(0, target.find('/'));
			std::find(result.serials.begin(), result.serials.end(), serial) == result.serials.end())
			result.serials.push_back(serial);
	}
	archive_read_free(a);
	if (!spool.empty())
		unlink(spool.c_str());
	// (A tar reader takes a stream that breaks off at its start for an empty archive: a download that
	// failed is never a whole pack, and an archive that gave nothing is not one either.)
	if (result.ok && source.failed)
	{
		result.ok = false;
		result.error = (stop && stop()) ? "stopped" : "the download failed";
	}
	else if (result.ok && result.files == 0)
	{
		result.ok = false;
		result.error = "nothing in it could be unpacked";
	}
	return result;
}
} // namespace PS5TexturePacksExtract
