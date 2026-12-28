#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# Crux2 - build the notification relay (build/notify-relay.elf).
#
# A payload the title sends to the payload loader on port 9021 when it cannot post the console's
# notification itself (ps5/elevation/notify-relay; the title's side: frontend/ps5_notify.cpp). Built
# as build-broker.sh builds the write broker. The only line on stdout is the program's path.
#
#   ps5/tools/build-notify-relay.sh [output]

set -euo pipefail

ps5=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
root=$(dirname "$ps5")
out=${1:-$root/build/notify-relay.elf}
export PS5_CLANG=${PS5_CLANG:-$(command -v clang || true)}
sdk=$(bash "$ps5/tools/build-payload-sdk.sh")   # (the pinned SDK, its startup code knowing firmware 14)
export PS5_PAYLOAD_SDK=$sdk

source=$ps5/elevation/notify-relay/notify_relay.c
mkdir -p "$(dirname "$out")"
if [[ ! -f $out || $source -nt $out || ${BASH_SOURCE[0]} -nt $out || $sdk/.stamp -nt $out ]]; then
    # (under another name until it is whole: a build that fails leaves nothing that looks current)
    "$sdk/bin/prospero-clang" -std=c17 -O2 -Wall -Wextra -Werror -Wl,--build-id=none \
        -o "$out.new" "$source" -lSceNotification >&2
    "$sdk/bin/prospero-strip" "$out.new" >&2
    mv -f -- "$out.new" "$out"
fi
# The loader reads the ELF up to the end of its section table: nothing may follow it.
python3 "$ps5/elevation/validate-elevation-helper.py" "$out" >&2
# The slot the title fills: there once, empty, and under the name ps5_notify.cpp looks for.
python3 - "$out" "$ps5/frontend/ps5_notify.cpp" >&2 <<'EOF'
import re
import struct
import sys

program = open(sys.argv[1], "rb").read()
name = re.search(r'kSlotMagic\[24\] = "([^"]+)"', open(sys.argv[2], encoding="utf-8").read())
if not name:
    sys.exit("ps5_notify.cpp has no kSlotMagic")
magic = name[1].encode().ljust(24, b"\0")
if program.count(magic) != 1:
    sys.exit(f"the relay has {program.count(magic)} slots, not one")
at = program.index(magic) + len(magic)
capacity, length = struct.unpack_from("<II", program, at)
if capacity != 16384 or length != 0 or program[at + 8 : at + 8 + capacity] != bytes(capacity):
    sys.exit("the relay's slot is not an empty one of 16 KiB")
print("Notification relay's slot validated.")
EOF
echo "$out"
