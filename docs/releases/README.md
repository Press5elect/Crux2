# Crux2 releases

The notes of each release as published on GitHub (`Press5elect/Crux2`), newest first. The short
entry of every version, published or not, is in [`../../CHANGELOG.md`](../../CHANGELOG.md), which
stays at the repository's root because the build copies it into the title folder for What's new.

| Release | Published | Notes | Main points |
| --- | --- | --- | --- |
| v1.0.32 | not published yet | [`v1.0.32.md`](v1.0.32.md) | Ubershaders: new effects are drawn at once while their own shader is compiled; optimised shaders always replace the quick ones; the CRKD Les Paul, Xbox edition; the first game fix of Crux2's own (SCES-53247 at 60 fps) |
| v1.0.31 | 2026-12-29 | [`v1.0.31.md`](v1.0.31.md) | Scrambled textures from Graphics DMA Batching fixed (issue 33); less processor and GPU work in some games; PS3 controllers through a USB Bluetooth adapter (experimental); RTE `f562643` |
| v1.0.30 | 2026-12-28 | [`v1.0.30.md`](v1.0.30.md) | The graphics driver's waits for the GPU fixed, its submissions on a thread of their own; helpers for firmware 14.20 to 14.42 (a user runs it on 14.42) |
| v1.0.29 | 2026-12-25 | [`v1.0.29.md`](v1.0.29.md) | Automatic GPU Tuning (a third less GPU time in SLUS-21376 at 6x); USB guitars (experimental); less work for the EE, VU and GS threads; PCSX2 master of 2026-12-23; profile trained again |
| v1.0.28 | 2026-12-15 | [`v1.0.28.md`](v1.0.28.md) | More texture packs (the PS2 texture pack catalog's free packs on the Internet Archive, MEGA, MediaFire and Google Drive); cheats from GameHacking.org; 7z/LZMA packs unpacked; PCSX2 master of 2026-12-15 |
| v1.0.27 | 2026-12-13 | [`v1.0.27.md`](v1.0.27.md) | Texture upscaling on the GPU (RTE: Edge-Keeping, FSR 1, FSRCNN, Real-ESRGAN); older save states converted; two rounds of bug fixes; PCSX2 master of 2026-12-10 |
| v1.0.26 | 2026-12-01 | [`v1.0.26.md`](v1.0.26.md) | Arcade games (Namco System 246/256, PCSX2x6's code) with a setup guide; PCSX2 master of 2026-11-30 |
| v1.0.25 | 2026-11-28 | [`v1.0.25.md`](v1.0.25.md) | Graphics memory at 8x no longer runs out (driver frees what the GPU is done with; memory from the top); audio output on its own thread; VU1 state on its own cache lines; fast writes to console storage |
| v1.0.24 | 2026-11-24 | [`v1.0.24.md`](v1.0.24.md) | The GS thread split in two (reading and drawing), on by default; per-game graphics switches read at each game's start; profile trained again |
| v1.0.23 | 2026-11-22 | [`v1.0.23.md`](v1.0.23.md) | Interface freezes fixed (memory cards, texture packs, network shares); anti-aliasing per game, SSAA at the chosen resolution; games on the M.2 storage; Driver Core Kept Free on |
| v1.0.22 | 2026-11-17 | [`v1.0.22.md`](v1.0.22.md) | The graphics thread no longer spends half its time creating textures (two switches, on); about fifty interface bugs fixed; native modules made on Windows; PCSX2 master of 2026-11-17 |
| v1.0.21 | 2026-11-16 | [`v1.0.21.md`](v1.0.21.md) | A game's settings open at once with many cheat files; the interface asks the emulator for less when a screen opens; covers from a second collection, by serial |
| v1.0.20 | 2026-11-16 | [`v1.0.20.md`](v1.0.20.md) | The interface laid out anew (Home, the library's filter row, a game's page, the quick menu, settings in eight areas, search and pins); anti-aliasing in one row; the HD texture pack manager; a performance overlay in three sizes. Not yet run on a console |
| v1.0.19 | 2026-11-15 | [`v1.0.19.md`](v1.0.19.md) | HDR10; network shares set up on the console; light gun (GunCon 2 setup, steady aim, PlayStation Move); trophy pop-ups; texture packs over 10 connections; startup video; recomp kit with the release; PCSX2 v2.9.179 |
| v1.0.18 | 2026-11-01 | [`v1.0.18.md`](v1.0.18.md) | Settings > Folders; accurate floating point (FPU, VU0, VU1); MihawkGen frame generation; Show the movement; frame generation fixes at 30 fps and 120 Hz |
| v1.0.17 | 2026-10-31 | [`v1.0.17.md`](v1.0.17.md) | VRR (experimental); graphics driver on a core of its own; less GS-thread work; Mesa main of 2026-10-31; PCSX2 v2.9.150 (includes the unpublished v1.0.16) |
| v1.0.15 | 2026-10-25 | [`v1.0.15.md`](v1.0.15.md) | Every setting's description rewritten; version in the top bar; a lost wake-up fixed |
| v1.0.14 | 2026-10-24 | [`v1.0.14.md`](v1.0.14.md) | Frames queue while a game is behind |
| v1.0.13 | not published | [`v1.0.13.md`](v1.0.13.md) | Notes written and a ZIP built, but no tag or GitHub release; its changes reached users with v1.0.14 |
| v1.0.0 | 2026-10-23 | [`v1.0.0.md`](v1.0.0.md) | The first release (PCSX2 v2.9.138) |

Not published: v1.0.1 to v1.0.12 and v1.0.16 (development versions; their changes are in the next
published release's notes), an earlier v1.0.19 and v1.0.20, whose work was reverted out of the branch
([`../history/v1.0.19-v1.0.20-reverted.md`](../history/v1.0.19-v1.0.20-reverted.md)). The v1.0.18
notes were restored here from the commit that held them (25410ab; removed by the revert, which
went back to the tag's tree); they match the GitHub release's body.

Since v1.0.18 the notes use the short form (Added, Changed, Fixed, Installation, Reporting
problems, Source and licensing, Build versions, SHA-256). A new release adds its page here and a
row in this table ([`../dev/releasing.md`](../dev/releasing.md)).
