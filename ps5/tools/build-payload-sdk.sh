#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - the SDK the payloads are built with (build-elevator.sh, build-broker.sh, build-notify-relay.sh),
# taken from OGBox (ps5/tools/build-payload-sdk.sh): the pinned payload SDK with its startup code (crt1.o)
# built again from the same revision's source and patches/payload-sdk/, so that the payloads start on
# firmware 14.00 to 14.42. The title keeps the SDK as pinned.
#
#   ps5/tools/build-payload-sdk.sh      prints the SDK's folder (build/payload-sdk)
set -euo pipefail

ps5=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
root=$(dirname "$ps5")
sdk=$(bash "$ps5/tools/setup-sdk.sh")
fork=${PS5_PAYLOAD_SDK_FORK:-$root/../PS5_PayloadSDK}
patch=$ps5/patches/payload-sdk/crt-firmware-14.patch
out=$root/build/payload-sdk
revision=$(<"$sdk/.ps5-sdk-revision")
stamp="$revision $(sha256sum "$patch" "${BASH_SOURCE[0]}" | cut -d' ' -f1 | tr '\n' ' ')"

if [[ ! -f $out/.stamp || $(<"$out/.stamp") != "$stamp" ]]; then
    clang=$(readlink -f "${PS5_CLANG:-$(command -v clang)}")
    llvm=$(dirname "$clang")
    work=$(mktemp -d)
    trap 'rm -rf "$work"' EXIT
    git -C "$fork" archive "$revision" crt | tar -x -C "$work"
    patch -s -p1 -d "$work" < "$patch"
    : > "$work/Makefile.inc"      # (it only looks for LLVM, which is named here)
    make -s -C "$work/crt" crt1.o CC="$llvm/clang" LD="$llvm/ld.lld" >&2
    rm -rf "$out"
    mkdir -p "$(dirname "$out")"
    cp -a "$sdk" "$out"
    install -m 0644 "$work/crt/crt1.o" "$out/target/lib/crt1.o"
    printf '%s' "$stamp" > "$out/.stamp"
fi
echo "$out"
