# Building Crux2

How the title is built on an x86-64 Linux PC, what it is built from, and how the pins are kept
current. Release builds have their own steps in [`releasing.md`](releasing.md).

## What sits beside this repository

Crux2 is built on Mihawk's PS5 Vulkan Template and its stack, checked out beside this repository (the sandbox elevation helper, from BlackBearReloaded's
ps5-native-app-boilerplate, is vendored in `ps5/elevation/` and built by `build-elevator.sh`):

| Checkout | What Crux2 takes from it |
| --- | --- |
| `../PS5_Vulkan` (`PS5_VULKAN_DIR`) | The link recipe, the native tool, `libc.prx`, the packaging, the console tools (ps5vkctl, klog, FTP) and the RADV build (`tools/build-radv.sh`, which names the PS5 Mesa revision it pins) |
| `../PS5_Mesa` (`PS5_MESA_FORK`) | RADV for the console; `build-radv-crux2.sh` makes a local `crux2-radv` branch in it (nothing is pushed) |
| `../PS5_PayloadSDK` | The payload SDK fork and its platform layer, exported at the revision `ps5/tools/setup-sdk.sh` pins |
| `../PS5_Crux2Recomp` (optional, `PS5_CRUX2RECOMP_DIR`) | paraLLEl-GS's sources; without it `crux2recomp/` in this repository is used |

`ps5/tools/bootstrap.sh --check` reports what is there; without `--check` it clones and builds what
is missing (the payload SDK at PS5_Vulkan's pin, the native tool and `libc.prx`, RADV's release
archive, ps5vkctl, PCSX2 in `vendor/pcsx2`, this repository's SDK pin). It needs git, cmake,
clang 18 or later, python3, glslangValidator, spirv-opt (spirv-tools, for a test), rsync, curl, zstd and make. The console's address
goes in PS5_Vulkan's `.env` (`PS5_HOST=...`), which every console tool reads; never commit it.

The link needs LLD 21 or later: the SDK's tools take the newest `llvm-config-NN` they find (23 down
to 15; `LLVM_CONFIG` names another), and LLD 18 and 20 only warn "unknown -z value:
nodynamic-undefined-weak" and make the core's weak references (a thread-local's `_ZTH...` init
function) imports, which the native tool refuses: "no public SDK stub exports required symbol
_ZTH10g_xmmtypes". On Ubuntu, apt.llvm.org's `llvm-toolchain-<release>-23` gives `clang-23 lld-23
llvm-23` (the 2026-12-07 build was made with 23.1.8; set `PS5_CLANG=/usr/lib/llvm-23/bin/clang` too).

## The commands

```bash
ps5/tools/bootstrap.sh --check          # what is there and what is missing
ps5/tools/fetch-pcsx2.sh                # PCSX2 at the pin with ps5/patches/pcsx2/ps5.patch
ps5/tools/fetch-rte.sh                  # RTE at the pin in vendor/rte (build.sh runs it; texture upscaling)
ps5/tools/build-radv-crux2.sh           # RADV with ps5/patches/mesa-27 (long; after a Mesa patch change)
ps5/tools/build.sh                      # libraries, link, sign, notices: dist/PPSA99249/
PS5PX_VERSION=v1.0.19 ps5/tools/build.sh   # the version shown in the title (none by default)
ps5/tools/check-imports.py              # the title's imports, by provider
```

`build.sh` runs `build-deps.sh` (the libraries: libsmb2, curl, OpenSSL, libvpx and the others,
into `.deps/`), builds paraLLEl-GS (`build-parallel-gs.sh`), compiles `vendor/pcsx2` and
`ps5/{common,frontend}` with the SDK's toolchain, and links and packages with `link-title.sh`
(which also copies `README.md` and `CHANGELOG.md` into the title folder). `--compile` stops before
the link.

| Variable | Meaning |
| --- | --- |
| `PS5PX_VERSION` | The version the build is made as (`v1.0.19`): About page, top bar, updater |
| `PS5PX_RELEASE=1` | A release build; only from a clean tree, otherwise build.sh says so and makes a developer build ("v1.0.18 - developer build", whose updater offers that version's release) |
| `PS5PX_PGO` | `use` (the default when `ps5/pgo/crux2.profdata` is there), `generate`, `cs-generate`, `off` |
| `PS5PX_ALLOW_STALE=1` | Build even when the source check finds a pin behind  |
| `PS5_CLANG` | The host clang the compiler wrappers drive (default `clang`) |

`build/ps5/build-identity.txt` and the boot log's second line carry one digest over every input of
the build.

## RADV

The title links `.deps/native/radv-crux2` in PS5_Vulkan when it is there, else PS5_Vulkan's own
release archive (which has none of Crux2's patches). `build-radv-crux2.sh` takes PS5 Mesa at the
revision PS5_Vulkan pins, commits each patch of `ps5/patches/mesa-27` (the default;
`CRUX2_MESA_PATCHES=ps5/patches/mesa` for the older 26.2.5 series) on a local `crux2-radv`
branch, and builds the archive. The boot log's Mesa revision is that local branch's, not one on
GitHub. **`build.sh` does not rebuild RADV**: after a Mesa patch changes, run it yourself. HDR10
output needs an archive built with `0020`. The patches are described in [`patches.md`](patches.md)
and [`ps5/patches/mesa-27/README.md`](../../ps5/patches/mesa-27/README.md).

## Pins and the source check

Where each pin lives, and its value on this branch (the v1.0.18 tree plus b075fe1):

| Source | Pinned in | Pin |
| --- | --- | --- |
| PCSX2 | `ps5/tools/fetch-pcsx2.sh` (`revision=`) | `a06903e805d0` (master of 2026-12-23: `af128f3b8106`'s MTVU ring buffer, IPU and GS blending fixes, then 8 commits of display circuit, scan mask and page rearranging fixes; `1c58e78ee9c8` in v1.0.28, `cf68d5193632` in v1.0.27, `8b37ff471f8f` in v1.0.26, `840774630f7a` in v1.0.22 to v1.0.25) |
| Payload SDK fork | `ps5/tools/setup-sdk.sh` (`sdk_revision=`) | `88d6e41` (over upstream's v0.45 release; `3345cde` in v1.0.26, `b5efad5` over v0.42 before) |
| PS5_Vulkan | `ps5/tools/bootstrap.sh` (`vulkan_revision=`); the checkout beside this repository is checked against it | `7f492b4` (v1.0.18 was built with `f410e67`) |
| PS5 Mesa | PS5_Vulkan's `tools/build-radv.sh` (`mesa_revision=`) | `1ba9874` (at PS5_Vulkan `f410e67` and `ace98a9`) |
| Mesa main (the 27.0-devel merge) | `ps5/patches/mesa-27/0012` | `0618bfe0ffb` (2026-10-31), **held** (`ps5/patches/mesa-27/HOLD`: the 2026-11-15 refresh hung the GPU) |
| paraLLEl-GS, Granite, volk, Vulkan headers | `crux2recomp/ps5/tools/fetch-parallel-gs.sh` | `cc6184a`, `16e7395`, `47cddf7`, `11d6898` |
| PS2Recomp | `crux2recomp/ps5/tools/fetch-ps2recomp.sh` (`revision=`) | `d21b8ac` (2026-12-23; `e563698` in v1.0.25 to v1.0.28) |
| RTE (texture upscaling) | `ps5/tools/fetch-rte.sh` (`revision=`); not checked by `check-sources.sh` | `e3bcec4` (2026-12-07: 6x added; on RTE's main) |

The reverted v1.0.19/v1.0.20 work had moved several of these (PCSX2 to v2.9.166, the SDK to
`e105cf6`, PS5_Vulkan pinned at `ace98a9`, Mesa main to `6b41b56dea2`, PS2Recomp to `e563698`):
[`../history/v1.0.19-v1.0.20-reverted.md`](../history/v1.0.19-v1.0.20-reverted.md).

The rule ([`workflow.md`](workflow.md#the-rules)): before building, every source is checked against
what it follows, and a source that is behind is reported and its pin moved, with the patches on it
re-exported. `ps5/tools/check-sources.sh` does this (git ls-remote of each upstream, and PCSX2's
newest release tag), and `build.sh` runs it first. (Both went out with the revert in 883c832 and
were restored after it.)

### Checking by hand

```bash
git ls-remote --tags https://github.com/PCSX2/pcsx2 'v2.9.*' | grep -v '\^{}' | sort -t/ -k3 -V | tail -1
git ls-remote https://gitlab.freedesktop.org/mesa/mesa refs/heads/main
git -C ../PS5_Vulkan fetch && git -C ../PS5_Vulkan log --oneline -1 origin/main
git -C ../PS5_PayloadSDK fetch && git -C ../PS5_PayloadSDK log --oneline -1 origin/HEAD
```

Moving the PCSX2 pin: change `revision=` in `fetch-pcsx2.sh`, fetch the new revision into a fresh
checkout, apply `ps5.patch` and resolve what no longer applies, then `--export`
([`patches.md`](patches.md)). Moving Mesa main means regenerating `0012` (a three-way merge; the
commit message of a95b1bc describes the last one).

## Profile-guided builds

A build can be compiled with what the emulator does on the console. Three steps, the middle one on
the console:

1. `PS5PX_PGO=generate ps5/tools/build.sh` makes a profiling build (`build/ps5-pgo-generate`). LLVM's
   profile runtime is not in the SDK: `ps5/tools/build-profile-runtime.sh` builds it from
   compiler-rt at the SDK clang's own release (the script reads the version; llvmorg-18.1.3 when it was written;
   a clang between releases, as apt.llvm.org's 23.1.8 of 2026-12-01 before its tag, gives its commit on
   `release/<major>.x`, `07d1eed783f3` there, and that commit is taken) with three stand-ins (no host name, no
   `procctl`, `getpagesize` through `sysconf`); its counters are placed with the writable data
   (`link-title.sh`).
2. On the console, play the games the build should be good at. When a game or Crux2 closes, the
   counts go to `<data>/pgo/crux2-<start time>.profraw` (the boot log's `pgo:` lines); Settings >
   Log's copy takes them along. A file holds function names and counts only.
3. `ps5/tools/merge-profiles.sh <files or folders>` merges them into `ps5/pgo/crux2.profdata`
   (`PS5PX_PGO_EQUAL=1` with a folder per game weighs games alike); `PS5PX_PGO=use` compiles with it.

A profile does not have to be made again at every pin move. LLVM matches it to each function by name and a
hash of its control flow: a function that did not change keeps its counts, one that changed has them
discarded and is optimised as if never run. `ps5/tools/pgo-staleness.py` measures how much of the profile
that is: it compiles the hot parts of PCSX2 again as the PGO build does (`--all`: every file of the core and
of `ps5/`), collects the discarded functions (`-Wbackend-plugin`) and weighs each by its counts in the
profile (`llvm-profdata`), e.g. `pgo: 102 functions' counts discarded in 15 of 143 files (the hot parts):
2.06% of the profile's counts`, with the heaviest listed. `build.sh` runs it after a PGO build whose PCSX2
pin is not the one in `ps5/pgo/profile-pin.txt` (the pin the committed profile was made at; update it with a
new profile); `PS5PX_PGO_REPORT=1` runs it after every PGO build, `=0` never. When a new profile is worth
its console session is a judgement: nothing has yet measured what a given share costs in frame time, so
look at which functions are listed (the main loops matter, start-up code does not). On 2026-12-13 (cf68d51 with the two bug-hunt rounds) it was 2.06%, 1.91% of it
`_cpuEventTest_Shared` (`R5900.cpp`, changed by the rounds). At `1c58e78` (2026-12-15) it was 5.69%, 3.07% of it
`GSRendererHW::Draw` (upstream's frame-buffer-fetch blending change); at `a06903e` (2026-12-25) 6.22%, and a new profile was made.

BOLT (LLVM's post-link optimiser) was considered in place of PGO and not taken: it only lays out code
(PGO also decides inlining and branch weights), its profile is tied to the exact binary (stale at every
build, not only at pin moves), collecting one on the console needs Linux `perf` (not there) or a port of its
instrumentation runtime, nobody has tried whether the console's loader takes a binary BOLT rewrote, and the
hottest emulation code is the recompilers' output, which neither touches.

`PS5PX_PGO_SPLIT=1` (cold splitting, cache-directed sort, a second round's counts) is off by
default: measured on the console on 2026-10-12, it played worse than the first round's profile
alone. The committed profile is `406b1522964e` (2026-12-25): a profiling build of the PCSX2 `a06903e` sources
(99201119299edc94) played on the console for 21 minutes, four PS2 games, merged with `b6b7b6263fd7` below, each side
counting alike (`PS5PX_PGO_EQUAL=1`, the new run's folder and one with the old `.profdata`; weight 16 to 1): merged as they
are, a function whose code changed has the new run's counts only and looks 16 times colder than it is. Before it,
`b6b7b6263fd7` (2026-12-15): a profiling build of the PCSX2 `1c58e78` sources
(139323b8b0082f32, both v1.0.28 settings on) played on the console for 27 minutes, four PS2 games with Texture
Upscaling (Real-ESRGAN, 6x) on, merged with `b6efc751da44` below (a function whose code changed takes the new
run's counts only). Before it, `b6efc751da44` (2026-12-11): a profiling build of the PCSX2 `cf68d51` sources
(e2c421704c443e88) played on the console for 43 minutes, five PS2 games and one arcade game with Texture
Upscaling on, merged with `8d4da7d30b0b` below. Measured on the PC with `-Wbackend-plugin` in 13 hot files
(the GS renderer, texture cache, Vulkan device, VU interpreter, microVU, VIF unpack, EE recompiler): 771
functions' counts were discarded as out of date with `8d4da7d30b0b`, none with the new profile.
Before it, `8d4da7d30b0b` (2026-11-24): six games played with the GS thread split on two
threads (G6, `ps5/pgo/runs-2026-11-24-g6`) merged with `280c0407b57f` below, so that what this round did not
run keeps its counts. Before it, `280c0407b57f` (v1.0.23; named in every release's build table): six
games played with MTVU on (2026-11-22, the v1.0.23 sources) merged with the four training rounds of
2026-11-21/22 (MTVU on and off) and with v1.0.22's `f965a89d3a30`, so that what this round did not
run (MTVU off, paraLLEl-GS, texture packs) keeps its counts; functions whose code changed take the
new runs' counts only.

## Link-time optimisation

The emulator's core, recompilers and GS are built with PCSX2's `LTO_PCSX2_CORE` (ThinLTO at `-O3`).
Checked on the PC: the same imports as without it, no native thread-local storage (the console's is
emulated), frame pointers kept in functions that call others. On the console it was worth about 3%
in the measured scene.

Everything is compiled with `-mllvm -combiner-reduce-load-op-store-width=false` (`codegen_flags` in build.sh, and the
link in link-title.sh, which generates the core's code): without it LLVM writes one byte of a 32-bit register it
changes one bit of, and the next read of the whole register stalls ([`open-work.md`](open-work.md)).

## The recomp kit

`ps5/tools/make-recomp-kit.sh <version> [out]` packs the recomp kit (`ps5/recomp/`, with Crux2
Recomp's runner files and patches), and `build-recomp-windows.sh` builds PS2Recomp's converter for
Windows for it (needs `g++-mingw-w64-x86-64-posix gcc-mingw-w64-x86-64-posix`). The kit takes Crux2
Recomp's runner files (`ps5/runner/`: `crux2_recomp_config.h`, `tools/vu1_recomp.py`,
`tools/build-runner-module.py`) and patches from a checkout of
[Press5elect/PS5_Crux2Recomp](https://github.com/Press5elect/PS5_Crux2Recomp) beside this one
(`git clone https://github.com/Press5elect/PS5_Crux2Recomp ../PS5_Crux2Recomp`);
`build-recomp-windows.sh` falls back to this repository's `crux2recomp/` for the patches. When the patches here are
newer than that repository's (since PS2Recomp `d21b8ac`, 2026-12-23), name with `CRUX2_RECOMP_DIR` a folder that has its
`ps5/runner/` and this repository's `crux2recomp/ps5/patches/ps2recomp/`: v1.0.29's kit was made so. `make-release-zip.py` makes the kit
for every release (`--no-kit` leaves it out). Using the kit is
described for users in [`../native-modules.md`](../native-modules.md).
