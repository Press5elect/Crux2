#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - RTE (Runtime Texture Enhancement, RTE by Press5elect) at the pinned revision, in vendor/rte,
# for texture upscaling (Settings > Graphics: the hash cache's textures drawn again larger by compute
# filters; GS/Renderers/HW/GSTextureCache_RTE.cpp). build.sh compiles RTE into the title when
# vendor/rte is there; without it the setting does nothing.
#
#   ps5/tools/fetch-rte.sh              fetch it from github.com/Press5elect/RTE, or from RTE_MIRROR
#                                       (a local clone or another URL) when set; prints vendor/rte's
#                                       path, or nothing when the pin can't be had
#   ps5/tools/fetch-rte.sh --revision   print the pin
#
# vendor/rte is a git checkout of the pin, so the notices (ps5/tools/stage-notices.py) name its
# revision. Moving the pin: change `revision` below (a commit on RTE's main). Made from OGBox's
# ps5/tools/fetch-rte.sh (OGBox by Press5elect).
set -euo pipefail

ps5=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
root=$(dirname "$ps5")
vendor="$root/vendor/rte"
# 4f39051 (2026-12-12): FSRCNN (half precision), Real-ESRGAN, xBRZ, and the scheduler's spreading of the
# networks over frames (Config::spread); 2x, 4x and 6x as before.
revision=4f39051cdf26c92ae7740d5d2a6f1a478b07fd3a
source=${RTE_MIRROR:-https://github.com/Press5elect/RTE}
[[ -d $source ]] && source=$(cd "$source" && pwd)

if [[ ${1:-} == --revision ]]; then
    echo "$revision"
    exit 0
fi
if [[ -f $vendor/src/vk_backend.cpp && $(git -C "$vendor" rev-parse HEAD 2>/dev/null) == "$revision" ]]; then
    echo "$vendor"
    exit 0
fi
tmp="$vendor.tmp.$$"
trap 'rm -rf "$tmp"' EXIT
rm -rf "$tmp"
mkdir -p "$(dirname "$vendor")"
if ! git clone --quiet --no-checkout "$source" "$tmp" 2>/dev/null \
    || ! git -C "$tmp" cat-file -e "$revision^{commit}" 2>/dev/null; then
    echo "fetch-rte.sh: no RTE at ${revision:0:10} in $source (RTE_MIRROR): the title is built without RTE" >&2
    exit 0
fi
git -C "$tmp" -c advice.detachedHead=false checkout --quiet "$revision"
rm -rf "$vendor"
mv "$tmp" "$vendor"
echo "vendor/rte: RTE ${revision:0:10} from $source" >&2
echo "$vendor"
