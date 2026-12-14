#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - the HD texture packs' names and unpacking (frontend/ps5_texture_packs_logic.h and
# ps5_texture_packs_extract.cpp) on a PC, with the address and undefined-behaviour sanitizers.
#
#   ps5/tests/texturepacks/run-texturepacks-tests.sh <work folder>
#
# Builds the libarchive the title links (.deps/src/libarchive, ps5/tools/build-deps.sh fetches
# it) for the PC, and unpacks libarchive's own RAR and RAR5 test archives as a stream of small
# pieces, the way a download hands them over. Prints "texturepacks: N checks passed".
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ps5=$(cd "$here/../.." && pwd)
front="$ps5/frontend"
src="$ps5/../.deps/src/libarchive"
work=${1:?usage: run-texturepacks-tests.sh <work folder>}
mkdir -p "$work"
[[ -d $src ]] || { echo "no libarchive source: run ps5/tools/build-deps.sh" >&2; exit 2; }
# LZMA and bzip2 as the console has them (ps5/tools/build-deps.sh), when the PC has their headers.
codecs=OFF
codec_flags=()
codec_libs=()
if [[ -f /usr/include/lzma.h && -f /usr/include/bzlib.h ]]; then
    codecs=ON
    codec_flags=(-DCRUX2_ARCHIVE_CODECS)
    codec_libs=(-llzma -lbz2)
fi
[[ -f $work/libarchive.codecs && $(cat "$work/libarchive.codecs") == "$codecs" ]] || rm -rf "$work/libarchive"
if [[ ! -f $work/libarchive/libarchive/libarchive.a ]]; then
    cmake -S "$src" -B "$work/libarchive" -G Ninja -DCMAKE_BUILD_TYPE=Release -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF \
        -DENABLE_UNZIP=OFF -DENABLE_TEST=OFF -DENABLE_OPENSSL=OFF -DENABLE_MBEDTLS=OFF -DENABLE_NETTLE=OFF -DENABLE_LIBB2=OFF \
        -DENABLE_LZ4=OFF -DENABLE_LZMA="$codecs" -DENABLE_ZSTD=OFF -DENABLE_BZip2="$codecs" -DENABLE_LIBXML2=OFF -DENABLE_EXPAT=OFF \
        -DENABLE_ICONV=OFF -DENABLE_ACL=OFF -DENABLE_XATTR=OFF -DENABLE_PCREPOSIX=OFF -DENABLE_PCRE2POSIX=OFF -DBUILD_SHARED_LIBS=OFF \
        >"$work/libarchive.log" 2>&1
    cmake --build "$work/libarchive" --target archive_static >>"$work/libarchive.log" 2>&1
    echo "$codecs" > "$work/libarchive.codecs"
fi
# libarchive's test archives, decoded from uuencode.
mkdir -p "$work/archives"
python3 - "$src/libarchive/test" "$work/archives" <<'PY'
import binascii, sys, pathlib
src, out = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
for name in ["test_read_format_rar.rar", "test_read_format_rar_compress_normal.rar", "test_read_format_rar_multi_lzss_blocks.rar",
             "test_read_format_rar5_multiple_files_solid.rar", "test_read_format_rar5_stored_manyfiles.rar", "test_read_format_rar5_compressed.rar",
             "test_read_format_7zip_lzma1.7z", "test_read_format_7zip_lzma2.7z", "test_read_format_7zip_bzip2.7z",
             "test_compat_xz_1.txz", "test_compat_bzip2_1.tbz"]:
    data = bytearray()
    for line in (src / (name + ".uu")).read_text().splitlines():
        if line.startswith("begin") or line.strip() in ("", "end", "`"):
            continue
        try:
            data += binascii.a2b_uu(line)
        except binascii.Error:
            nbytes = (((ord(line[0]) - 32) & 63) * 4 + 5) // 3
            data += binascii.a2b_uu(line[:nbytes])
    (out / name).write_bytes(bytes(data))
PY
flags=(-g -O1 -Wall -Wextra -Werror -std=c++20 -fsanitize=address,undefined -fno-sanitize-recover=undefined -I "$front" -I "$src/libarchive")
clang++ "${flags[@]}" "${codec_flags[@]}" "$here/texture_packs_test.cpp" "$front/ps5_texture_packs_extract.cpp" "$front/ps5_broker.cpp" -pthread \
    "$work/libarchive/libarchive/libarchive.a" -lz "${codec_libs[@]}" \
    -o "$work/texture_packs_test"
"$work/texture_packs_test" "$work/archives" "$work/out"

# The catalog's pack files read (frontend/ps5_texture_catalog_yaml.h) with the rapidyaml the title
# links (.deps/src/rapidyaml), when it is there.
ryml="$ps5/../.deps/src/rapidyaml"
if [[ -d $ryml ]]; then
    if [[ ! -f $work/ryml/libryml.a ]]; then
        cmake -S "$ryml" -B "$work/ryml" -G Ninja -DCMAKE_BUILD_TYPE=Release -DRYML_BUILD_TESTS=OFF >"$work/ryml.log" 2>&1
        cmake --build "$work/ryml" --target ryml >>"$work/ryml.log" 2>&1
    fi
    clang++ "${flags[@]}" -DCRUX2_CATALOG_YAML -I "$ryml/src" -I "$ryml/ext/c4core/src" -I "$work/ryml/src" "$here/catalog_test.cpp" \
        "$work/ryml/libryml.a" -o "$work/catalog_yaml_test"
    "$work/catalog_yaml_test"
else
    echo "no rapidyaml source: the catalog's YAML is not tested (ps5/tools/build-deps.sh fetches it)"
fi
