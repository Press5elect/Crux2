#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - fetch PCSX2 at the pinned revision into vendor/pcsx2 and apply
# the port's changes (ps5/patches/pcsx2/ps5.patch).
#
#   ps5/tools/fetch-pcsx2.sh            fetch and patch (does nothing when it is there)
#   ps5/tools/fetch-pcsx2.sh --export   write the working tree's changes back to the patch
#
# PCSX2's source is not kept in this repository: the build takes upstream's tree
# as it is at the revision below and lays the port's changes over it, so what the
# port changed in PCSX2 is one file to read.

set -euo pipefail

ps5=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
root=$(dirname "$ps5")
vendor="$root/vendor/pcsx2"
patch="$ps5/patches/pcsx2/ps5.patch"
# PCSX2 master of 2026-12-15 (1c58e78: interpreter sqrtf, FPU ACC clamp, VU-INT masks and RNEXT, EE-JIT fixes, GS:VK optional push descriptors).
revision=1c58e78ee9c8459bf8f9be0330863d0d1cd1cae4
url=https://github.com/PCSX2/pcsx2
# g_SaveVersion's high half at the pin (pcsx2/SaveState.h). A pin whose PCSX2 has another one saves
# states older builds cannot read: the step goes into SaveState.h's conversion list (with the code that
# reads the old layout), then this line follows. Checked after every fetch and export, and by
# check-sources.sh against PCSX2's master.
save_version=9A5D

# Warns when vendor/pcsx2's g_SaveVersion is not save_version's (a pin moved over a save-state change).
check_save_version() {
    local found
    found=$(sed -n 's/.*g_SaveVersion = (0x\([0-9A-Fa-f]\{4\}\) << 16).*/\1/p' "$vendor/pcsx2/SaveState.h" | head -1)
    if [[ -z $found ]]; then
        echo "warning: g_SaveVersion not found in vendor/pcsx2/pcsx2/SaveState.h" >&2
    elif [[ ${found^^} != "${save_version^^}" ]]; then
        cat >&2 << EOF2
warning: PCSX2 at this pin saves states as version $found, this script expects $save_version.
  States made by builds at the old pin will not load unless a conversion step is written:
  add the step to the list above g_PS5OldestConvertedSaveVersion (pcsx2/SaveState.h), make the code
  that reads the changed part read the old layout for older versions, then set save_version=$found here.
EOF2
    fi
}

if [[ ${1:-} == --export ]]; then
    mkdir -p "$(dirname "$patch")"
    git -C "$vendor" add -N .
    {
        echo "Crux2's changes to PCSX2 (the PS5 port), on PCSX2 $revision."
        echo "Copyright (C) 2026 Press5elect. GPL-3.0-or-later, with the attribution term of NOTICE"
        echo "(GPL-3.0 section 7(b)): keep \"Crux2 by Press5elect\". PCSX2 itself: PCSX2 Dev Team."
        echo
        git -C "$vendor" diff "$revision"
    } > "$patch"
    echo "wrote $patch ($(grep -c '^diff --git' "$patch") files)"
    check_save_version
    exit 0
fi

if [[ -f $vendor/CMakeLists.txt ]]; then
    echo "vendor/pcsx2 is there ($(git -C "$vendor" rev-parse --short HEAD))" >&2
    check_save_version
    exit 0
fi

mkdir -p "$vendor"
git -C "$vendor" init --quiet
git -C "$vendor" remote add origin "$url"
git -C "$vendor" fetch --quiet --depth 1 origin "$revision"
git -C "$vendor" checkout --quiet FETCH_HEAD
git -C "$vendor" apply --whitespace=nowarn "$patch"
echo "vendor/pcsx2: $revision with the PS5 changes" >&2
check_save_version
