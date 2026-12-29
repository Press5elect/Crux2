# Handover (2026-12-13)

Where Crux2's work stands, for whoever picks it up next. The rules and the loop are in
[`workflow.md`](workflow.md); the full list of what is unfinished or untested is in
[`open-work.md`](open-work.md). This page says what was done last, what state it is in, and what
to do next. Rewrite it in place at the next handover.

## State

- The work branch; everything below is in v1.0.31 (`## v1.0.31 (2026-12-29)` in
  [`CHANGELOG.md`](../../CHANGELOG.md)), not published yet; its first build is on main (`d75e70f`), the third only on the work branch. The last published release is
  v1.0.30 (2026-12-28), on main's `c659ebc`.
- PCSX2 at the pin `a06903e` plus `ps5/patches/pcsx2/ps5.patch`, which applies to a fresh checkout at the pin. The
  owner keeps the pin so that the profile need not be trained again.
  RADV from Mesa `22445b4` (`radv-crux2`, patches to 0028), RTE `f562643`, profile `406b1522964e`.
- Last build: release v1.0.31 (fourth build: identity `1a1107d47fdb6ff9`, build 192, commit `2475e23`; the first two, `503a225` and `255bba5`,
  could not read USB controllers on a console; the third, `22031a5`, ran there with a PS3 controller, whose rumble
  could stay on; none of them is to be published), prepared 2026-12-29:
  `dist/release-v1.0.31/`, notes in [`../releases/v1.0.31.md`](../releases/v1.0.31.md). This build ran on a
  console for 22 minutes: PS3 controller by Bluetooth, rumble and PS button confirmed by the owner. The recomp kit needs the PS5_Crux2Recomp patches rebased on PS2Recomp `d21b8ac`, which are not on that
  repository's main: take them from an earlier kit's `recomp/runner/` (`CRUX2_RECOMP_DIR`). A failed attempt leaves
  `.deps/recomp-windows/ps2recomp` unpatched: remove `.deps/recomp-windows/SOURCES.txt` before the next.
  No module was made with its recomp kit yet.

## The last work

1. **Bug hunt, round 1** (`94473b6`). Nine areas read separately: network, `bp_pcsx2.cpp`, host and
   platform, input and audio, the PCSX2 patch, settings and the quick menu, storage and shares, the
   graphics port, the library and drawing. About 79 findings, each checked against the code before
   it was fixed.
2. **Bug hunt, round 2** (`3e10c2a`). Round 1's own changes reviewed, and the parts round 1 did not
   read (memory cards, the updater, the crash handler, native modules, game fixes, the VU soft float,
   arcade, GS and shader presets, the intro, screenshots, the keyboard). About 38 findings.
3. **Backups** (`a03ebc3`), from a boot log: an automatic backup begun when a game closed was still
   copying the cards (61 files, 503 MB to a share) when the next game opened its card. A card whose
   size or time changed while it was read is now read again; still changing after three reads, the
   backup is not kept.
4. **Save states across PCSX2 versions, and PGO after a pin move.** Load Older Save States (on
   since a v1.0.25 state played on the console) converts states of 9A59-9A5C (v1.0.8 to v1.0.25) as they load, one step per upstream
   `[SAVEVERSION+]` change. A save-layout audit of `ps5.patch` found that Crux2 saved SIO2's
   `transferBytes` inside PCSX2's part since v1.0.26 (upstream's states and Crux2's then failed to load in
   each other): it is now an optional entry of its own, and v1.0.26-and-later states are still read.
   `fetch-pcsx2.sh` warns when a pin moves over a save-state change, `check-sources.sh` compares master's
   version, and `ps5/tools/pgo-staleness.py` (run by `build.sh` after a pin move) says how much of the
   profile is discarded (2.06% today). BOLT was considered and not taken (`building.md`). Details and the
   test plan: [`open-work.md`](open-work.md), "Save states across PCSX2 versions".

What each round fixed, area by area, and what was left with the reason, is in
[`open-work.md`](open-work.md), "Code read-through for bugs (2026-12-13)".

Sub-agents' fixes were all reviewed; four were corrected before committing, and the lessons stand
(see [`workflow.md`](workflow.md)): the shares file was renamed straight over the old one (an exFAT
rename can report success and keep the old file: move it aside to `.old` first); a lock added to
the log write could deadlock a crash handler that logs (taken out; the comment says why); the
updater's new 413 answer had no message; a restore could begin in the moment a game start was
asked for but not yet running (`PS5BootPending`).

## Checked on the PC (build `0f2bb9cdd90a2b5d`, again for `7f2395cdbd8d7fb2`, `9b9d88f2a7abca9a` and `b242e66331528bee`)

- Build without new warnings; `stage-notices.py --check` passes (289 files).
- Host tests: all passed (with both backup suites).
- Interface: crawl 0 failed (two runs), inventory nothing lost (756 rows), settings text 0 problems,
  shots 0 failed.
- Shader presets, downloads (36 checks), compute effects (337 checks, on the PC's driver), card sync
  (21 checks), game fixes: all passed.
- For `9b9d88f2a7abca9a`: host tests, crawl 0 failed (two runs), inventory nothing lost (757 rows),
  settings text 0 problems, release check, the PGO report end to end, the pin-move warning against a
  tree at another version. The state conversion itself cannot run on the PC (PCSX2's core is not
  built for it).
- For `b242e66331528bee` (the setting on by default, the conversion in the boot log): host tests, crawl
  0 failed (two runs), inventory nothing lost (757 rows, the new default blessed), settings text 0
  problems, the patch applies at the pin.
- Not run: the libsmb2 VFS suite and `run-vfs-tests.sh` (no `LIBSMB2_PREFIX` on this machine). The
  torn-card case of the last fix is not in the host tests.

## To test on a console

1. A restore under way, then a game started: refused with "A backup is being restored", the game
   starting once it ends.
2. Shares (SMB/FTP): add and remove shares, export a card, restore: no file lost or left behind.
3. Card sync while a card is changed; an update download.
4. Games with mipmaps and long sessions (stale targets freed): no missing textures, no memory growth.
5. HDR on and off.
6. A game using the VU soft float; an arcade game's SRAM and its saved states.
7. A USB pad plugged in and out; the Move without controller 1.
8. A native module (read at each start now).
9. A forced crash: the report is written and the title closes.
10. Close a game whose card changed and start another at once: the backup finishes, or says the card
    was being written.
11. Save states: one made by v1.0.26 or later, and a new one, load (a PS2 game and an arcade game). A
    v1.0.25 state (9A5C, the FPU step) loaded and played in SLUS-20827 on build `9b9d88f2a7abca9a`. Still to
    see: one of v1.0.21 or earlier (9A59, all four steps); the boot log now names the version converted
    (`save state: converting one of version ...`).

## Observations from the last boot log (build `0f2bb9cdd90a2b5d`)

- SLUS-20827, 6.4 minutes: 99% speed on average, 1% low 53.9 frames a second.
- NM00026, 4.4 minutes: 98% on average, 1% low 36.8. The long frames (the longest 1.4 s) fall in the
  arcade boot (544-565 s: I/O processor reboots, one of 1.35 s, while the 860 recorded pipelines are
  made); after that it ran at full speed but for two dips to 57-58 frames a second.
- The arcade game creates 40-60 small textures a second in play (`graphics: ... surfaces created`):
  upstream's texture cache with its 300-texture pool. Not changed; measure before acting on it.
- `pgs-pipeline-cache.bin` (26 MB, 5 shading variants, 5759 driver entries) was checked whole. It is
  written only while paraLLEl-GS runs, and then whole (every 2 minutes during the background compile,
  then at most every 30 s when something is new). paraLLEl-GS was off in this run.

## Next

- The console results of the list above; take out whatever shows no benefit or does harm. Load Older Save
  States is on by default since a v1.0.25 state played on the console (2026-12-13); a v1.0.21-or-earlier
  state is the one still to try.
- The items left in [`open-work.md`](open-work.md) that need a console (VIF1 batch debt, the reconnect
  throttle, USB pad edge cases, the crash save's PCSX2 lock).
- Before a release: `ps5/tools/check-sources.sh` and move any pin that is behind, then the release
  steps in [`releasing.md`](releasing.md), only when the owner asks.
