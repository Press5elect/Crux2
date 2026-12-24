#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Press5elect
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional term (GPL-3.0 section 7(b)): keep the attribution "Crux2 by Press5elect"; see NOTICE.
# What radv_set_live_tuning's choices do to the commands of the same frame (run-driver-tests.sh): check_live_tuning.py <folder>
# with tuning-none.txt (never set), tuning-0.txt ... tuning-3.txt, each RADV_DEBUG=dumpibs's text.
import re
import sys
from collections import Counter

folder = sys.argv[1]
failed = 0


def check(ok, what):
    global failed
    print(f"{'ok' if ok else 'FAILED'}: {what}")
    failed += not ok


def lines(name):
    text = open(f"{folder}/tuning-{name}.txt", errors="replace").read()
    return [re.sub(r"\x1b\[[0-9;]*m", "", line).rstrip() for line in text.splitlines()]


def draws(text):
    """Each draw with the two registers as they stand when it is made."""
    state, out, register = {}, [], None
    for line in text:
        m = re.search(r"(SPI_SHADER_PGM_RSRC[34]_PS|PA_SC_BINNER_CNTL_0|DB_SHADER_CONTROL) <- ", line)
        if m:
            register = m[1]
            state[register] = ""
        elif re.search(r"[A-Z0-9_]+ <- ", line) and not line.startswith("                "):
            register = None
        if register:
            m = re.search(r"(CU_EN|BINNING_MODE|PRIMITIVE_ORDERED_PIXEL_SHADER) = (.*)", line)
            if m:
                state[register, m[1]] = m[2].split()[0]
        if re.match(r"\s*(c0\w+ )?.*DRAW_INDEX", line):
            out.append((state.get(("DB_SHADER_CONTROL", "PRIMITIVE_ORDERED_PIXEL_SHADER")), state.get(("PA_SC_BINNER_CNTL_0", "BINNING_MODE")),
                        state.get(("SPI_SHADER_PGM_RSRC3_PS", "CU_EN")), state.get(("SPI_SHADER_PGM_RSRC4_PS", "CU_EN"))))
    return out


runs = {name: lines(name) for name in ("none", "0", "1", "2", "3")}
check(runs["none"] == runs["0"], f"nothing asked for: the same {len(runs['0'])} lines of commands")
for name, text in runs.items():
    print(f"    tuning {name}: (ordered, binning, CUs 0-15, CUs 16-31):", dict(Counter(draws(text))))
base = draws(runs["0"])
check(len(base) > 500 and {d[0] for d in base} == {"0", "1"}, "the frame has ordered draws and others")
for name in "123":
    bits, tuned = int(name), draws(runs[name])
    check(len(tuned) == len(base), f"tuning {name}: as many draws")
    check(all((t[1] != b[1]) == bool(bits & 2 and b[0] == "1") for b, t in zip(base, tuned)),
          f"tuning {name}: " + ("ordered draws, and only they, are not binned" if bits & 2 else "binning as it was"))
    check(all((t[2] != b[2]) == bool(bits & 1) for b, t in zip(base, tuned)),
          f"tuning {name}: pixel shaders " + ("on every compute unit" if bits & 1 else "on the compute units they had"))
    # Nothing else: the lines the change adds are of these registers only (and IB_CONTROL, a buffer's length).
    other = Counter(l for l in runs[name] if "<-" in l) - Counter(l for l in runs["0"] if "<-" in l)
    names = {re.search(r"(\w+) <-", l)[1] for l in other}
    check(names <= {"IB_CONTROL", "PA_SC_BINNER_CNTL_0", "SPI_SHADER_PGM_RSRC3_PS", "SPI_SHADER_PGM_RSRC4_PS"}, f"tuning {name}: no other register written ({sorted(names)})")
# The wave size a pipeline asks for is the one it gets: only the ordered shader's.
waves = {name: Counter(m[1] for line in lines(name) if (m := re.search(r"\bPS_W32_EN = (\d)", line))) for name in ("0", "wave32")}
check(set(waves["0"]) == {"0"} and set(waves["wave32"]) == {"0", "1"}, f"waves of 32 for the ordered shader when it asks ({waves})")
sys.exit(failed != 0)
