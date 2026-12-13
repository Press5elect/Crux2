#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
"""Crux2 - how much of the committed PGO profile the sources still use.

    ps5/tools/pgo-staleness.py            the hot parts of PCSX2 (GS, recompilers, VU, VIF, SPU2, IPU, EE/IOP core)
    ps5/tools/pgo-staleness.py --all      every file of PCSX2's core and of ps5/
    ps5/tools/pgo-staleness.py --list N   the N heaviest functions whose counts are discarded (default 15)

Each file is compiled again as the PGO build compiles it (build/ps5-pgo-use: run a PGO build first),
to nowhere, with the compiler's profile warnings on. LLVM matches the profile to a function by its
name and a hash of its control flow: a function whose code changed since the profile was made has its
counts discarded ("hash mismatch", -Wbackend-plugin), and is optimised as if never run. Each such
function is weighed by its counts in the profile (llvm-profdata), so the report says how much of the
work the profile saw is now optimised blind:

    pgo: 3 functions' counts discarded in 2 of 140 files: 0.02% of the profile's counts

A pin move or a large change to a hot file raises it; a new profile (docs/dev/building.md, "Profile-
guided builds") brings it back to 0. Nothing is written but the report (stdout).
"""
import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CORE = os.path.join(ROOT, "vendor", "pcsx2", "pcsx2") + os.sep
PS5 = os.path.join(ROOT, "ps5") + os.sep
HOT_DIRS = ("GS/", "x86/", "SPU2/", "IPU/")
HOT_FILES = re.compile(r"^(VU|Vif|R5900|R3000|Interpreter|COP|FPU|MMI|Hw|Dmac|Gif|MTGS|MTVU|Counters|vtlb|Memory|Sif|IopDma|IopHw|iR)")
QUIET = ("-Wno-profile-instr-unprofiled", "-Wno-profile-instr-out-of-date", "-Wno-backend-plugin")
MISMATCH = re.compile(r"warning: (\S+): function control flow change detected \(hash mismatch\) (\S+) Hash = \d+ up to (\d+) count discarded")


def wanted(path, every):
    if path.startswith(PS5):
        return every
    if not path.startswith(CORE):
        return False
    if every:
        return True
    rel = path[len(CORE):]
    return rel.startswith(HOT_DIRS) or bool(HOT_FILES.match(os.path.basename(rel)))


def command_for(entry):
    args = shlex.split(entry["command"])
    out, skip = [], False
    for arg in args:
        if skip:
            skip = False
            continue
        if arg in QUIET or arg in ("-MD", "-MMD"):
            continue
        if arg in ("-o", "-MF", "-MT", "-MQ"):
            skip = True
            if arg == "-o":
                out += ["-o", os.devnull]
            continue
        out.append(arg)
    return out + ["-Wbackend-plugin", "-Wno-error"]


def profile_of(build):
    flags = os.path.join(build, "configure-flags.txt")
    text = open(flags).read() if os.path.exists(flags) else ""
    m = re.search(r"-fprofile-use=(\S+)", text)
    return m.group(1) if m else os.path.join(ROOT, "ps5", "pgo", "crux2.profdata")


def profdata_tool():
    for name in ("llvm-profdata-23", "llvm-profdata"):
        if shutil.which(name):
            return shutil.which(name)
    for ver in range(30, 17, -1):
        path = f"/usr/lib/llvm-{ver}/bin/llvm-profdata"
        if os.path.exists(path):
            return path
    return None


def weights(tool, profile):
    """Each function's total count (entry and blocks) in the profile, and the profile's total."""
    text = subprocess.run([tool, "show", "--all-functions", "--counts", profile], capture_output=True, text=True).stdout
    total, each, name = 0, {}, None
    for line in text.splitlines():
        line = line.strip()
        if line.endswith(":") and not line.startswith(("Hash", "Counters", "Function count", "Block counts")):
            name = line[:-1]
        elif line.startswith("Block counts:") and name:
            counts = [int(x) for x in re.findall(r"\d+", line)]
            for key in {name, name.split(";")[-1]}:
                each[key] = each.get(key, 0) + sum(counts)
        elif line.startswith("Function count:") and name:
            for key in {name, name.split(";")[-1]}:
                each[key] = each.get(key, 0) + int(line.split(":")[1])
        elif line.startswith("Total count:"):
            total = int(line.split(":")[1])
    return each, total


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--all", action="store_true")
    parser.add_argument("--list", type=int, default=15)
    parser.add_argument("--build", default=os.path.join(ROOT, "build", "ps5-pgo-use"))
    args = parser.parse_args()

    if not os.path.exists(os.path.join(args.build, "build.ninja")):
        sys.exit(f"pgo-staleness: no PGO build in {args.build} (PS5PX_PGO=use ps5/tools/build.sh first)")
    ninja = shutil.which("ninja") or os.path.expanduser("~/.local/bin/ninja")
    compdb = subprocess.run([ninja, "-C", args.build, "-t", "compdb"], capture_output=True, text=True, check=True).stdout
    entries = [e for e in json.loads(compdb) if e["file"].endswith((".cpp", ".c", ".cc")) and wanted(os.path.realpath(e["file"]), args.all)]
    seen, unique = set(), []
    for e in entries:
        if e["file"] not in seen:
            seen.add(e["file"])
            unique.append(e)

    def run(entry):
        result = subprocess.run(command_for(entry), cwd=entry["directory"], capture_output=True, text=True)
        return entry["file"], result.returncode, result.stderr

    found, failed = [], []
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        for path, code, err in pool.map(run, unique):
            if code != 0:
                failed.append(path)
            for m in MISMATCH.finditer(err):
                found.append((os.path.relpath(m.group(1), ROOT), m.group(2), int(m.group(3))))

    tool = profdata_tool()
    profile = profile_of(args.build)
    each, total = weights(tool, profile) if tool and os.path.exists(profile) else ({}, 0)
    lost = sum(each.get(name, 0) for _, name, _ in found)
    files = len({f for f, _, _ in found})
    share = f"{100.0 * lost / total:.2f}% of the profile's counts" if total else "the profile's counts could not be read"
    print(f"profile {profile}")
    print(f"pgo: {len(found)} functions' counts discarded in {files} of {len(unique)} files"
          f" ({'every file' if args.all else 'the hot parts'}): {share}")
    for path, name, peak in sorted(found, key=lambda f: each.get(f[1], 0), reverse=True)[: args.list]:
        weight = each.get(name, 0)
        part = f"{100.0 * weight / total:.3f}%" if total else "?"
        print(f"  {part:>8}  {path}  {name}  (block counts up to {peak})")
    if failed:
        print(f"pgo-staleness: {len(failed)} files did not compile here (not counted):")
        for path in failed[:10]:
            print(f"  {os.path.relpath(path, ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
