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
# f562643 (2026-12-29): Backend::prepare (Real-ESRGAN's weights unpacked while the game starts, not in the
# first image's frame) and documentation; 630e615 (2026-12-12): costs learnt from sums of frames (an Esr layer's was never learnt with
# everything in bands); c719d1f: a large texture's first (edge filter) image made in row bands over frames too;
# a28ca56: Real-ESRGAN's first layer in row bands too (a console log: a 54 ms frame when the
# first 1024 x 1024 networks began); 7a0f59e: Real-ESRGAN's networks outlive their objects (PCSX2's hash cache lets a texture
# go and makes it again) and run in row bands (sources up to 1024 x 1024); on 4f39051: FSRCNN (half
# precision), Real-ESRGAN, xBRZ, the scheduler's spreading of the networks over frames (Config::spread).
revision=f562643db70d0ef979a95fc16a7365cab616d84b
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
