# Open work

What is known to be unfinished, untested on a console, or deliberately left. Update it when an
item is done or something new is learned; delete what no longer applies.

## State of the branch

- The branch was reverted to the v1.0.18 release tree in 883c832 (the owner asked to go back to
  the release on GitHub). The v1.0.19/v1.0.20 work is in history before it:
  [`../history/v1.0.19-v1.0.20-reverted.md`](../history/v1.0.19-v1.0.20-reverted.md). Do not assume
  anything from it is in the tree.
- b075fe1 and the work after it are Unreleased ([`CHANGELOG.md`](../../CHANGELOG.md)). **Nothing of
  it has run on a console**; the host tests and the interface crawl pass.
- After v1.0.26 (2026-12-07, Unreleased): PCSX2's pin moved to master `8f1e37b` (17 commits, `ps5.patch`
  applied without a conflict), then on 2026-12-11 to `cf68d51` (16 more; the one conflict, `VUops.cpp`, is
  upstream's interpreter sticky-flag fix, which Crux2's accurate VU flags already do: Crux2's side kept) and the SDK's to `88d6e41`; texture upscaling by RTE (below). PCSX2 moved again
  after v1.0.27, on 2026-12-15, to `1c58e78` (40 commits; five files conflicted: `iMMI.cpp` and
  `iR5900MultDiv.cpp` were upstream's own fixes of PMADDUW with `$zero` and DIV's quotient, which Crux2 had fixed,
  upstream's side taken; `FPU.cpp` and `VUops.cpp` keep Crux2's soft-float paths with upstream's `sqrtf` and ACC
  clamp in the others; `GSDeviceVK.cpp` keeps frame generation's extra pictures on upstream's now optional push
  descriptors; save states stay 9A5D; run on the console on 2026-12-15 in the profiling build 139323b8b0082f32: four PS2 games, 27 minutes, both new v1.0.28 settings on, no crash or hang).
  On 2026-12-23 it moved to `af128f3` (42 commits; three files conflicted: `MTGS.cpp`, where upstream now reads a VU
  program's packets in parts and Crux2's wait counters went inside its loop, `Gif_Unit.cpp` and `GSRendererHW.cpp`,
  both sides kept; save states stay 9A5D; not run on a console), and on 2026-12-24 to `a06903e` (8 commits of GS
  and game database fixes; one conflict, `GSState.cpp`'s FlushPrim: upstream's new scan mask test joined Crux2's
  `fb_sprite_blit`; save states stay 9A5D; not run on a console).
  PS2Recomp moved the same day from `e563698` to `d21b8ac` (30 commits; def-jam-vendetta-recomp's patch conflicted in
  18 files and was rebased, its header says which side each part follows: the converter is all upstream's; the
  software GS, the SPU2, the IOP's batches and the clock stay the patch's). On the PC: the native-module test
  gives the same 3,420,184 instructions and 26 checks as before; PS2Recomp's own suite (without its software GS
  tests, which are written for its own GS; VENDETTA_GS_ASYNC=0) fails 24 of 448 against 23 of 373 before, the two new ones expecting
  upstream's SPU2 and IOP batches. No game's module has been made with it, and nothing of it has run on a
  console or in the Windows recomp kit. On 2026-12-12 paraLLEl-GS moved to `e687f14` (Granite `3b24327`): both patches applied
  as they were; `fetch-parallel-gs.sh` now commits def-jam-vendetta-recomp's new files too, so `--export`
  no longer copies them into `ps5.patch`.
- The pins were moved on 2026-11-15 (PCSX2 master after v2.9.179, PS5_Vulkan
  `7f492b4`, the SDK `3345cde` with upstream v0.45's C++ runtime, PS2Recomp `e563698`); `check-sources.sh`
  reports every source current. None of it has run on a console. Save states from before don't load.
- The settings' revamp, phase 3 (bp_settings.cpp, bp_settings_home.cpp, bp_settings_words.cpp; the
  words of settings-text.yaml applied): checked on the PC only (the crawl, the shots, the inventory).
  Not run on a console. To check there: every area and section opens and its rows behave as before
  (lists, ranges, bindings and their capture, actions, the network share being added, the memory
  cards and their manager, the log, achievements' sign-in); a game's own settings from the library
  and the quick menu (Game options, Patches and cheats), L3 (Use Global Setting, clear a binding),
  the touch pad's switch to all games and back, and that what is changed there is written to the
  game's file and to PCSX2.ini; the texture-pack manager's "Texture settings of the game"; Restart
  and NextStart rows (Takes effect) and the quick menu's "Apply changes now"; pins and Changed lately
  kept across starts ([PS5UI] Pins, RecentChanges); the search's keyboard (a USB or the phone's one
  too); readability at Text size Largest and Interface size 70%; the skins (light ones: Brutal,
  Clay, Gloss) on the new layout; how fast the home is drawn (what is changed is looked at again every
  half second: about 700 values, twice; see phase 5 for the PC's figure). The README names settings
  by their area, section and PCSX2-style labels since phase 5.
- The interface's speed (`run-bigpicture-tests.sh <folder> bench`, [`testing.md`](testing.md)):
  **PC figures only, nothing profiled on a console.** On the PC a frame of any screen is 25 to 200
  microseconds of the interface's own code (4,000 to 22,000 vertices), with 33 games or 3,033: the
  frames are not where time goes. The changes of screen are: opening the quick menu with pins asked
  the Backend for its game list three times and for 64 pages of rows (0 and 19 now), the Settings
  for the game list once (0 now). To check on a console: that the quick menu, the Settings and a
  game's settings (Square on Home, a game's page) open quicker than before with a large library;
  the Statistics page, the settings' search for games, the card manager's game names and the texture
  pack manager's after a scan, a rename or a favourite (they read the library's list now, which is
  asked for again only when `gamesGeneration()` moves); pinned settings in the quick menu (made once
  as it opens, the rows of all games only when a pin is not one of the game's own); long titles cut
  with "..." in every view. Left as it is: a game's page still opens the game's settings once to
  read them and Game Specific Settings opens them again (one `openGame` each; a Backend that kept the last
  game's patches would save the second); the Settings look at what is changed every half second
  (about 600 values read); the library is drawn under an open game page; the first frame of a
  screen with text of a new size makes its glyphs (FreeType) once.
- The interface revamp, phase 4A (bp_home.cpp; the top bar, the library's filter row and strip in
  bp_library.cpp): checked on the PC only (crawl, shots). Not run on a console. To check there: Home
  after the start-up, its Resume (the newest state: the one made at closing or a slot) and Game page;
  "Right now" with a real texture pack download, a disc in the drive and a share that answers or not;
  L1 / R1 through Home, Library and Disc, Options to the settings and back to the same tab, the
  "Right now" card opening the texture pack manager during a download; the filter row's All (every place
  at once) with USB drives and a share, and its Favourites / Never played / Collections chips; the
  strip's save state count (Backend::states for the focused game, once per game); choosing a disc
  for a running game (the filter row's places, L1 / R1); how fast Home is drawn with a few thousand
  games (since phase 5 its lists and counts are made once per change of the library, not every frame).
- The interface revamp, phase 4B (a game's page in bp_library.cpp, the quick menu in bp_quick.cpp):
  checked on the PC only (crawl, shots). Not run on a console. To check there: how long a game's page
  takes to open (it opens the game's own settings once to count them, its patches, cheats and memory
  card; texture packs from the manager's list); the Overview's description, which now asks
  PS5About (Wikipedia, [PS5] FetchAbout) for every game whose page is opened, not only the disc in
  the drive; the quick menu's Screenshot tile (PS5Shots::Take while the game is paused under the
  menu: is the picture the game's, and is the menu not in it); pinned settings changed in the quick
  menu (written to the running game's own settings where a game can have one, as the Settings do;
  Apply changes now for those the game takes at its start); how fast the quick menu is drawn with
  several settings pinned (their rows are made once when it opens, from every page).
- The interface revamp, phase 5 (polish): checked on the PC only (crawl, shots, inventory, host
  tests). Not run on a console. What changed: one order of the hints on every screen (bp_draw.cpp
  hintBar/orderHints); messages (toasts) in the top right corner over the clock; the settings' home
  cards' two summary lines; corner radii no longer multiplied twice by a skin's roundness; the cards'
  hairline edge (light skins, Contrast); entrances 0.2 s (0.14 s and fades only with Motion: Less);
  Home's lists and counts and the settings' id lookups cached; Change disc offers the drive's disc
  again (a Disc chip, L1 / R1); L3 on a game's own pinned value in the quick menu. On the PC the
  changed-from-default scan took 75 microseconds on average (470 at most) for 392 rows, every half
  second. To check there: readability of the toasts over the clock and over a running game; that a
  toast never hides something one needs (the Disc tab's R1 glyph sits close to it with three tabs);
  the skin sheets (shots 71-*) against the television; Change disc from an image to the drive's disc
  and back, and from the drive to an image; L3 in the quick menu on a game's own value.
- USB controllers: a DualShock 3 works on a console over its cable (build 190, boot log of 2026-12-29), read
  through the ugen nodes; guitars: issue 42 below. Xbox 360 pads, generic ones and drums have not been seen there.
- PS3 controllers by Bluetooth (`ps5_btpads.cpp`, `bluetooth/`; `[PS5] BluetoothPads`, off): pairing, connecting,
  buttons, rumble and the PS button (quick menu) work on a console with an RTL8761B adapter (build 192, boot log of
  2026-12-29: 9 drains in 5 s of play, 171 with build 190, and no 6144x6144 copies). To check:
  - The first call after pairing ended in "let go (its channels did not open)" after 8 s; the next one was ready
    in a second. Not explained.
  - Two pads; the cable put in to charge (it stays the same player); rest mode; copies of the pad (PIN 0000).
- Guitars (`ps5_guitar_logic.h`, `ps5_guitar_port.cpp`; under USB controllers, off): the PS3, Xbox 360,
  PS4 and PS5 layouts are from public descriptions and one published capture (a CRKD Les Paul's P3
  mode), tested on the PC only. To check with a guitar: each fret, the strum both ways, the whammy's
  whole travel, the tilt, Start and Select; that the first strum in a game puts it on port 1, and that
  unplugging it or closing the game gives the port back. The boot log has the guitar's first reports
  ("usb pads: guitar report").
- Issue 42 (CRKD Les Paul, Xbox edition, firmware 3.2.0), by its owner on a console with build 418776f: the PC
  setting (0351:1000) works by cable and through its receiver: the message to press Xbox, no quick menu from that
  press, port 1 taken by the first strum and given back on unplugging, all five colours. The phone setting
  (0351:5500) waits for the Xbox button too, then plays (all five colours not checked). Since that build its Xbox
  button and its whammy (byte 5, seen only from 0 to 0x18 in the log) are read, and the same message is shown: to check.
  Its Xbox setting (0351:1300, class ff but not the Xbox 360 protocol) and 0351:4161 are not read. Not known: whether
  0351:2000 and 3651:1000 have yellow and blue the other way round as well, and whether the start request
  (0xC1/0x01/0x0100, the light) matters. Every Xbox 360 pad gets the request, so one of those is to be tried.
- The console's trophy notifications were written anew (`ps5_notify.cpp`, `notify_relay.c`): to check,
  one achievement earned (its notification, picture and sound) and the "notify:" lines of the boot log.
- VRR has not been tried on a TV that has it.
- Surround: which console channel each ends up in has not been heard.
- Online play through the network adapter's DNS presets (PS2 Online, PS Rewired) has not been tried.
- The overlay's EE/GS/VU percentages are each thread's own report; whether a title may read
  another thread's processor time is not measured.
- The performance overlay's sizes ([PS5] OsdSize; ps5_osd.cpp, ps5_osd_draw.h, ps5_osd_logic.h with
  its host test `tests/osd/osd_logic_test.cpp`; pictured in the interface's shots 49c2-49c7). Not run
  on a console. To check: readability on a television from the sofa at OSD scale 100% (the design's
  pixels are a 1080-line screen's times the OSD scale: on the 2160-line output the overlay is twice
  as large in pixels as on a 1080-line one, and larger than the v1.0.2 panel was); Minimal, Compact
  and Full in each corner and top centre, with "Move the figures from corner to corner"; amber and red
  where a game is slow; "30 → 60" with frame generation; the card's footer (the kernel's temperature,
  the memory figure); a settings file from before it gets Custom when its switches match no size.
  Cost: the overlay is made 10 times a second and drawn every frame (about 150 thin bars and a few
  dozen text runs for Full); its GPU and GS-thread time is not measured.
- Not every setting has been tried one by one; paraLLEl-GS not in every game; native code modules
  and many PS2 accessories not tried. PGO's worth has not been measured before/after.
- Screen care: how fast a panel ages is not measured.
- Looks' black screen (GSDeviceVK_PS5.cpp, DoLook): the look's picture is now left in the shader
  read layout and PCSX2's vertex buffer bound again after the look's passes (the two causes the
  reverted eca7923/d01f2cd found). Not run on a console. To check: a Look (e.g. CRT) shows the game,
  the menus over it are drawn; the boot log has `look: frame 1 made, WxH from WxH`.
- Downsampling ([PS5] Downsample) and SMAA ([PS5] SMAA), both off by default (ps5_aa.h, ps5_aa.glsl,
  GSDevice::PS5Antialias, GSDeviceVK_PS5.cpp's DoDownsample/DoSMAA). Checked on lavapipe only
  (`tests/aa`). On a console, check: with Upscaling Off or CAS and 8x at 4K, Soft and Sharp show a
  picture with less shimmer than Bilinear, nothing shifted or cropped, the menus fine; the boot log's
  `picture: downsampling's passes made`, `picture: downsampled (Sharp) from ... to ...`, `picture:
  SMAA's passes made`, `picture: SMAA runs at WxH`; a paused game (menu open) looks the same as
  running; with frame generation and a look on top; HDR and debanding after it. GPU cost: the test
  window's `downsampling and SMAA` figure in the boot log's GPU line (and the overlay's conversions).
  Not measured: the cost at 8x-12x (Sharp's two passes reach up to 33 texels each at a ratio of 8).
- The HD texture pack manager (bp_textures.cpp, ps5_texture_pack_manager.cpp; the file work in
  ps5_texture_pack_store.cpp, host-tested in `tests/texturepacks/store_test.cpp`; the screen in the
  interface crawl). Not run on a console. To check: the manager lists packs on the console, a USB
  drive (elevated) and a share, with sizes (`texture packs: ... measured in` lines; how long 100k
  files take on a drive and over SMB); a move console to USB and back, and to a share (the share's
  copy is written with `ps5vfs_store_from`, file by file: its speed), stopped half-way (the source
  as it was, `replacements.crux2-moving` beside the target) and begun again; a delete stopped and
  finished; two downloads queued one after the other; the bar during a move. Free space: the
  console gives a title none (statvfs is a stand-in), so the "may not fit" question never comes on
  the console; a pack too large stops with the drive full. Whether rename() works on an exFAT USB
  drive from the elevated title (the move's last step there) is not known.
- PS Move: whether the console's own libSceMove gives a payload process Move data is unknown; the
  probe in [`../../ps5/probes/move/`](../../ps5/probes/move/README.md) (built, never run) calls it with
  the PS4's signatures and logs to `/data/crux2-move-probe.log`. Nothing in the title uses it yet.

## To do (the owner's list)

- **The sandbox helper's reference-count fix: restored (2026-12-12), to check on a console.**
  `fd0a129` (from OGBox 0.0.2, which still ships the same code) applied again: the helper trades its own
  counted references on the console's root with the title's on the sandbox, so neither exit releases
  references it never took (protocol version 2, `ok_unbalanced` when the helper's root is not the
  console's). The released v1.0.19's retry (`elevation.cpp`: up to 16 connection attempts) is kept as it
  was. Built and checked on the PC only (the helper's ELF check, host tests, release
  check). On a console: the boot log's elevation line says `granted` (not `granted the old way`); USB
  drives and shares as before; many quits and restarts of Crux2 with a USB drive in, without the console
  going down.
- The profiler's sync-wait statistics (`b51d391`: `ps5_sync_stats.h`, hooks in PCSX2's `MTGS.cpp`,
  `MTVU.cpp` and `Memory.cpp`, about 94 lines) were not brought back either; the owner left them
  out on 2026-11-16.

## The frontend review of 2026-11-16: fixed, to check on a console

A read-only review of the interface and the host code it drives (at `88e6acd`) found about fifty
bugs; the list with files and lines is in this file's history (`b580cc7`). All of them are fixed
in the commit after it. Checked on the PC only: the host tests, the interface's crawl with new
checks, the texture pack store's, the backup's and the shares' tests, and a compile for the PS5.
**None of it has run on a console.** To check there:

- The quick menu's Screenshot tile during a game; a texture pack download, the card manager's save
  search and "Find in" ending during a game (their results now go by the emulation thread).
- A pack moved to a real share: refused when one is there; stopped, gone on with, deleted
  (`replacements.crux2-copying` marks an unfinished copy; does the share take an empty folder?).
- Memory-card writes, card sync and a restore on an exFAT USB drive (the old file is kept as
  `<name>.old` until the new one is in place); a restore with a game started in its middle.
- Offline at start: covers and pictures say "no connection" and `no-cover.txt` is left alone;
  the title killed during a cover download: one message at the next start, then downloads again.
  Covers with two downloaders (up to six connections). "Share covers": pictures only.
- Controllers: "Map to Console Controller" on ports 2 and up with a multitap (the focus stays);
  a pin of a port 2 setting; with fewer controllers than ports the first one is mapped.
- A game's own SingStar or light gun choice put back to the global one (L3): the game follows
  the global choice at its start.
- Settings: "Internal resolution above 12x" at 6x (Left stays, Right 13x); the search's
  "Changed from Default" after putting a row back; Thread Pinning reads "Dedicated Cores
  (Default)" and is not marked changed on a new install.
- The library: quick views kept in Wall or Discs after a restart; a disc set's last played, time
  and favourite; More > The next disc in Shelves; the Disc tab's More (no Rename, Favourite, Hide);
  the game page after the texture pack or card manager closes.
- The keyboard: Delete after an accented letter; a full field; logs and What's New at Text size
  Largest; the managers at Interface size 70%; long messages scrolled with Up and Down.

Not reviewed: `ps5_covers_match.h`'s matching, `ps5_aim_logic.h`, `ps5_input_source_logic.h`,
`ps5_texture_packs_extract.cpp`, `ps5_services.cpp`, `ps5_card_sync.*`, `ps5_osd_draw.h`'s layout.
Known and left: a cover run where every answer was a 403 or 5xx still says "no connection".

## The graphics thread at 100%: texture creation (measured 2026-11-16, in progress)

A console profile (SCES-53247, 6x, blending basic, the threaded driver on; `profile all`) showed the
graphics thread on a processor 100% of the time with **47% of it under `GSDevice::FetchSurface` →
`GSDeviceVK::CreateSurface` → VMA `AllocateDedicatedMemory` → `radv_ps5_buffer_create`**: 28% in
the kernel's mapping calls and 18.7% in `radv_ps5_cpu_flush` (a `clflushopt` per line of a ~41 MB
target). The same share shows in light scenes (49% of a thread 55% busy), so it is a cost of every
frame, about 8 ms. The GIF and vertex handlers are about 20%; the recorder thread is 30% busy.

- **Measured with both switches on (the owner, 2026-11-16, SLUS-21376, 6x):** the thread is on a
  processor 30-60% of the time (100% before), the driver's share of it 1-3% (20%), nothing under
  `CreateSurface` among the 40 functions on the stack, and 38% of the busy window is the wait for
  the next image at present. The owner reports about 50% more speed. The surfaces still created
  are small textures from `GSTextureCache::CreateSource` (+0xd97e6: 50 to 200 a second) and a few
  from `Target::Create`, `Target::Update` and `Palette::Palette`. A run of the first game with
  both switches off (the caller of the large targets there) was not made.
- Why it costs: `GSTextureVK.cpp:243` asks for a dedicated allocation for every target of 512x448
  and more; the winsys zeroes each new buffer and flushes it (`radv_ps5_bo.c:136`); the pool
  (`GSDevice.cpp:685`) reuses only an exact size and format.
- **Not known yet: who creates a target every frame.** The profile's stack list stopped one line
  short. The build after this note logs `graphics: N surfaces created in S s (M MB): target WxH
  format F xCOUNT from +offset; ...` (offsets from the program's base, in `symbols.txt`) and lists
  40 functions on the stack. Candidates: `GSRendererHW.cpp:8913` (the draw's copy),
  `GSTextureCache.cpp:6639`, `:6329`, `GSRendererHW.cpp:4386`, `:5127`, `:10879`.
- The two switches, on by default since `6ce03c1`'s measurements (the owner's decision, 2026-11-16;
  the change of defaults has not been built or tested yet): `[EmuCore/GS] PS5SharedTargetMemory` (no dedicated
  allocation, VMA blocks of 512 MiB) and `[PS5] StreamZero` (`RADV_PS5_STREAM_ZERO=1`, Mesa patch
  0021: non-temporal zeroing in place of memset and the flush).
- To do after the caller is known: keep or round that caller's texture so the pool finds it. A
  follow-up in the driver: no zeroing at all for application memory that did not ask for it.
- Smaller candidates from the same study (each about 1% or less here): `Target::Update` unswizzles
  twice (`GSTextureCache.cpp:8290`); `GSGetRGBA8AlphaMinMax` and the CLUT loops with 256-bit
  vectors; adjacent blocks in one XXH3 update (`:9327`); the descriptor builder made only when
  textures changed (`GSDeviceVK.cpp:6430`); the last pipeline remembered (`:5718`).
- The menus: the thread is 55% busy without a game; the present path's fence waits spin for
  `GpuWaitSpinUs` (1500 µs) at 120 Hz. Not settled.

## Performance work of 2026-11-21: built, to measure on a console

Nothing of this was run on a console. Full report: the session's `crux2-performance-implementation-2026-11-21.md`.

- **PGO**: the changes alter the control flow of profiled hot functions (`recClearIOP`, `rcntUpdate`,
  `psxRcntSync`, `recMicroVU1::Clear`, `DescriptorSetUpdateBuilder`, `VKStreamBuffer::CommitMemory`,
  `KernelSemaphore::Post`), which then build without their profile. Train a new profile
  (`PS5PX_PGO=generate`, MTVU on and off) before a release, and A/B against v1.0.22 only after it.
- To check: the `clock:` line (if the thread processor clock costs microseconds, try Coarse Thread
  Times); the `counters:` line in a heavy VU1 scene (XGKICK waits, wake-ups that slept, unchanged
  microprogram uploads with Skip Unchanged Microprograms on); the profile's `generated code:` line.
- Audio: the time stretch must sound the same (bit-identical on a PC with the build's compiler).
- Profile: `ps5/pgo/crux2-2026-11-21.profdata` (`104619efcd21`, MTVU on and off, 2026-11-21 runs on
  build `ae9956016f6d9052`) is the base of build B (`f65d7e7bb670863b`); `crux2.profdata` is still
  `f965a89d3a30`. 570 functions the old profile had run were not run in training (paraLLEl-GS,
  texture packs, paletted lookups, the overlay, `CheckOverlapVerts`): cold in B.
- Second batch (on B, needs its own training round, G2 then B2): the GS UV+XYZ2 packed loop, the
  24-bit depth test order, one `temp_draw_rect` store, the inlined block address functions, the
  event test's clock ratio, and **IOP Stores Inline** (off). Not done: microVU JR/JALR jump-cache
  hits in generated code.
- Console 2026-11-21 (profiling build): thread processor time 0.85-0.92 us a call; VU wakes
  100-150/s (Coarse Thread Times not worth it); XGKICK waits almost all under 50 us and spun (the
  spin length cannot help); the VU ring never full.
- PCSX2 master is 10 commits past the pin (GS texture cache target selection, an IOP fix, the
  controller settings rework; four patched files): moved separately from this work.

## GPU work of 2026-11-22: measured, closed

Console logs (B4.4, B4.7, B4.9) show the games below full speed are GPU-bound; the investigation is the
session's `crux2-gpu-bottleneck-investigation-2026-11-22.md`.

- What helps: the internal resolution (6x keeps SLUS-21376, SLUS-21065, SCES-53247 at 98-99%) and the
  ordered view on (the default; SLUS-21376 98% against 91% off, 6x).
- Tried and removed: leaving the ordered view after draws that did not need it. In SLUS-21376 those draws
  alternate one by one with draws that need it (705/705, 962/961 a frame), so a target either leaves and
  comes back each draw (a full-target copy each way: 87-88% speed) or never leaves. Taking one-barrier
  draws into the view and fetching textures before the interlock were removed with it, untested (the second is
  back: "Automatic GPU Tuning" below).
- Deinterlacing (SCES-53247, adaptive) costs 0.09 ms a frame at 6x: not worth work.
- Kept in the test windows: pixels shaded by pass kind (with the overlay's GPU statistics off) and the
  names of the merge, deinterlace, post and clear passes. Not done: why render passes end (counting it
  in EndRenderPass voided RenderHW's trained profile).

## Graphics switches read at each game's start (2026-11-24): built, to check on a console

- `GSGameChanged` (`vendor/pcsx2/pcsx2/GS/GS.cpp`) re-reads the PS5 rows of Graphics > Advanced
  (`PS5HoldFeedbackLayout`, `PS5RTNoCompression`, `PS5SkipRedundantBarriers`, `PS5ROVKeepPass`,
  `PS5ReuseRTCopies`) with the game's own settings. At a game's start it is queued while the VM is still
  Initializing, and it required a Running VM: whether it ran depended on how long the GS thread took to
  get to it. In the owner's logs it ran only for SLUS-20228 and SCUS-97399 (long pipeline precompiles),
  never for SLUS-21376, SCES-53247, SLUS-21065, SLUS-21452, SLUS-20965. Now Initializing counts too.
- To check: a game's own `PS5HoldFeedbackLayout` on, and the boot log shows "graphics (this game):
  render targets a draw has read stay in the feedback loop layout" at its start, for SLUS-21376.

## GS thread split (2026-11-24): built, to check on a console

- `[EmuCore/GS] PS5GSSplit` (0 off, 1 check on one thread, 2 two threads, the default since the owner's
  decision of 2026-11-24; GS Thread Split in Graphics > Advanced). B5.2/B5.3 on the console: SLUS-21376 4x
  100% (3 s under 95%, 1% low 59.7) against v1.0.23's 99% (12 s); SLUS-21065 4x 99%; no crash. Design: the session's `crux2-gs-thread-split-design-2026-11-24.md`. Code:
  `vendor/pcsx2/pcsx2/GS/GSSplit.cpp` (queue, DRAW thread, start/stop), GSState's `PS5Split*`/
  `PS5FlushPrimDraw`/`PS5CopyParseState`, GS.cpp and MTGS.cpp routing.
- The FRONT side (GSSplitFront, MTGS thread) reads the GIF packets; draws, uploads, CLUT loads, moves, vsyncs
  and resets go to g_gs_renderer in order. Not used (logged) with CPU/GPU-target CLUT fixes, hardware AA1, a
  game's move handler or GSC_IRem, GS dumping, paraLLEl-GS.
- To check on a console: the picture the same with 1 and 2 as with 0 (screenshots at fixed moments); speed of
  SLUS-21376 (4x and 6x) and SLUS-21065 with 2 against 0; save and load states, resets, settings changes and
  game changes with it on; the boot log's "gs split:" lines (items a frame, DRAW thread busy, waits).
- The training profile does not match FlushPrim, FlushWrite, Write and the MTGS loop any more: compare 0 and 2
  in the same build; retrain once the split is kept.
- The DRAW thread's time is not in the overlay's or the test window's GS figure (only the MTGS thread's).

## Render targets without compression by default (2026-11-26): built, to check on a console

- `[EmuCore/GS] PS5RTNoCompression` defaults to on (the owner's decision: the games played ran better with
  it on). Colour render targets get no DCC, so the whole-image decompress on entering the feedback-loop
  layout never runs; the cost is no fast clears and no DCC bandwidth saving. To check: the same games
  with it off and on at 6x and 8x (GPU time, `FD` in the test windows), and a picture without faults.

## The write broker (2026-11-26): built, untested on a console in Crux2

- `ps5/broker` (the payload, `write-broker.elf`) and the Client are taken from OGBox (db63d46), where
  the owner's write test measured it at about 200 MiB/s past 2 GiB on /data while the title's own
  writes fell to a few MiB/s. Crux2's Session and File (`ps5/frontend/ps5_broker.cpp`) send through it,
  with `[PS5] WriteBroker` on (off by default, rule 7): a texture pack moved onto /data (COPY, the
  broker reads and writes the file itself), a pack unpacked onto /data as it downloads, and a disc
  image made on /data (WRITE, 8 MiB pieces, 4 ahead; the FTP offload is not used then). A failure lets
  the broker end, then the title writes what it didn't confirm and the rest (the PC test kills it
  after 1 to 40 requests: the file is whole).
- To check on a console: a pack of several GB moved from a USB drive to the console, downloaded to
  the console, and a disc image of a DVD, with the setting off and on; the `broker:` lines (writing
  through the broker, the files, MiB and MiB/s at the end, or why not). Whether a file the payload
  creates can be renamed and deleted by the title (OGBox's move needed the same) and whether two
  brokers at once (a download and a move) both start.
- A move whose copy the broker failed part-way counts that file's copied bytes twice in the progress
  bar (the title copies it again from its start): cosmetic.

## The profiler and the GS split (2026-11-28): fixed

- `profile` runs sample the split's DRAW thread ("GS draw") as `drawing`; before, only the thread that
  reads the packets was sampled with the split on.

## Out of graphics memory at 8x (2026-11-28): Mesa patch 0024 in, to check on a console

- The owner's log of SLUS-21613 at 8x (B5.6): at scene changes the texture cache made 67-138 full-size
  5120x3584 targets in 10 s (5-10 GB; the allocations are an inlined `Target::ResizeTexture` in
  `GSRendererHW::Draw`), and twice (191 s, 460 s) `sceKernelAllocateDirectMemory` failed even after
  the pool was emptied and the GPU waited for: those draws went without their target. After the game the
  largest free run of direct memory was 2.5 GB (3.9 GB in an earlier session), against about 9.3 GB at
  its start; after other games it comes back. Not known: used or fragmented (the driver's breadcrumb
  doesn't give the size asked for, and the boot log gives only the largest free run).
- `[EmuCore/GS] PS5FreeStaleTargets` (off by default; the resolution is not touched): after
  `IncAge`, targets with age 2 or more that the 60-frame rule would free without loss (another target
  overlaps them, or their whole valid area is dirty) are freed, oldest first, their sources first, and the
  pool emptied: all of them after a failed allocation (`PS5NoteTextureMemoryShort`, from
  `GSDevice::FetchSurface`), or until the targets are under 6 GiB. The renderer's last channel-shuffle
  target is kept. Boot log: `texture cache: N targets ... freed`. To check on the console: the same game at
  8x with it on: no `Memory allocation failure` lines, and the picture of scene changes unchanged.
- B5.8's log (the same game at 8x with a texture pack, the setting on): no target was freed: the bursts are
  64-138 young targets (`ResizeTexture` growing them to 5120x3584), under the 6 GiB budget. What filled
  memory beside them: the texture pack's replacements (decoded copies in the title heap, up to 2 GiB, and
  their GPU textures in the hash cache, which has no memory limit), and the title heap never giving back
  what it freed: Crux2 did not call `ps5_heap_trim()` (ps5platform/heap.h asks a title to, every ~10 s).
  Now: every 10 s (bp_pcsx2.cpp), before the `memory after the game` line (which now gives the heap's
  mapped / in use / peak MiB), and in `GSDeviceVK::CreateSurface` before its retry. With the setting on, a
  failed allocation also frees the hash cache's unreferenced entries (replacements among them).
- B5.9's log (same game, same settings): the hash cache held 7 MB (replacements 0 MB) when memory ran out,
  the heap 524 MiB after the game, yet the largest free run after it was 4288 MiB (10315 at its start).
  So neither the pack's GPU textures nor the heap: the allocator keeping blocks, or direct memory broken
  into runs. Now logged (`graphics memory ...`: texture cache targets/sources/cached, pool, VMA blocks and
  allocations, direct memory free in all / runs / largest) at a game's start and end and, at most once a
  second, when a texture can't be made (GSDeviceVK::PS5LogMemory, ps5px_direct_memory_free in PS5Misc.cpp).
- The fix taken (2026-11-28, the owner: no more measuring): `[PS5] GraphicsMemoryFromTop` (off by default)
  sets `RADV_PS5_TOP_DOWN=1` for Mesa patch 0023: the driver's direct memory comes from the top of the pool
  (pieces under 16 MiB from the top 1 GiB, larger ones from the 1 GiB bands below), apart from guest memory,
  code and the title heap at the bottom, which with a texture pack churns all through a game. To check on the
  console: the same game at 8x with the pack and it on: no `Memory allocation failure`, and the `memory after
  the game` line near the start's figure.
- B5.11's log settled it: at the failure 460 MB of the pool was free, VMA held 5.1 GB (targets 3.3 GB),
  the heap under 1 GB: ~5 GB were held by none of them. The driver's PS5 winsys keeps a destroyed buffer's
  memory (a zombie) until the GPU has run what was submitted before it, and reaped zombies only when a later
  buffer was destroyed: never on allocation or its failure. Mesa patch 0024 reaps before every allocation
  and, on a failure with zombies left, waits for the GPU (up to 2 s), frees them and retries. Always on.
- Suspected, not proven: small render targets grown to the depth buffer's size ("RT and DS sizes need to
  match", GSRendererHW.cpp ~5195) make the 64-138 full-size targets.
- Was open: why the memory is not given back after the game (a leak, or the shared 512 MiB target
  blocks fragmenting direct memory).

## VU objects on cache lines of their own (2026-11-28): built, to measure on a console

- `perf` on a PC build at the pin (the Quake II homebrew's save state, MTVU on): 3-9% of the EE thread's
  work in `BaseVUmicroCPU::ExecuteBlock`, all on the load of `CpuMicroVU1->m_Idx`. `CpuMicroVU0/1` sat on
  the same 64-byte line as the end of `microVU1` (`cycles`, `totalCycles`, `p`, `q`), which the VU1 code
  on the MTVU thread updates in every block; the PS5 build had the same layout (`0x823b620`/`630`, line
  `0x823b600`). Now `alignas(__cachelinesize)` (microVU.h, microVU.cpp): the line is no longer shared.
  To measure on the console: an EE-heavy game with MTVU on, `profile all`, the emulation thread's share
  of `BaseVUmicroCPU::ExecuteBlock` and its speed, against B5.7.

## Wait loops across two blocks (2026-11-28): built, untested on a console

- The owner's `profile all` run of SLUS-21613 (B5.8): in the busy windows, 6.7% of the emulation thread's
  samples were two guest blocks, 003710F4 (`beql v0,v1,out` / `lw v0,0x24(s0)`) and 003710FC (`lw
  v0,0x2c(s0)`, `b 003710F4`): a spin on a word in memory. WaitLoop only fast-forwards a block that
  branches to its own start (`s_branchTo == startpc`); this loop is two blocks.
- `[EmuCore/Speedhacks] PS5WaitLoopSpan` (off by default, needs WaitLoop): `PS5IsSpinExit` (iR5900.cpp)
  recognises a block that is only a BEQ/BNE/BEQL/BNEL out of the loop, followed by at most 8 loads/nops
  and a B/J back to it (BEQ/BNE: its delay slot a load or a nop too); that block's not-taken side then
  takes iBranchTest's wait-loop path (cycles to the next event). The first 8 found are logged to emulog
  (`EE: a wait loop across two blocks at ...`). To check on the console: the same game with it on, the
  emulation thread's share of those blocks and its EE %, and that it plays the same.

## Audio output on its own thread (2026-11-28): built, untested on a console

- `[PS5] AudioOwnThread` (off by default): `AudioStream::EndWrite` copies each 64-frame chunk into a
  64-chunk queue and a worker ("SPU2 output", pinned to 10-12 under the thread layout) runs `WriteChunk`
  (expansion, SoundTouch, the output ring); SoundTouch writes into `m_ps5_stretch_out`, not the mixer's
  staging buffer. `EmptyBuffer`, `SetNominalRate`, `UpdateTargetTempo` and `SetStretchEnabled` wait for
  the queue to empty and hold the worker idle (`PS5Quiesce`). The mix (`spu2Mix`, voices, reverb, IRQs)
  stays on the EE thread: the next step is splitting what no game reads (the final mix) from it.
  To check: a `profile all` run with it on: SoundTouch and the output copy gone from the emulation thread.

## Arcade games, PCSX2x6's code (2026-12-01): one game played on a console

- From [PCSX2x6](https://github.com/PS2Homebrew-arcade/pcsx2x6) `253df1c6c072` (based on PCSX2 of 2026-06-06):
  the board's devices (`pcsx2/DEV9/AC*`, `common/ARCADE.h`) as they are; their hooks in the core redone on the
  pin, each behind `g_arcade_active` (true from an `.acgame`'s boot to its end): CDVD (mechacon version, NVRAM,
  i.LINK region, seek time in IOP cycles), the GS FINISH after the draw latency, SIO2's interrupt after its
  serial time, the dongle's terminator and no auto-eject, SIF0's busy bit, no ROM1 (PCSX2x6's 0xB0000000 ran past
  the 512 MB physical map and over vtlbdata's pointers: on a console the EE jumped to 0xFFFFFFFF), the NVRAM kept
  as it is (no PS2 language check) and no forced console language, no PS1 mode,
  SPU2's one-shot DMA write and S/PDIF mix, the sample rate of a System 256, the IOP's memory map (JVS, ATA,
  RAM, SRAM, UART), DEV9's DMA8 and async, the DAEMON thread workaround, the OSDSYS scan of a COH-H EELOAD.
  The EE/IOP clocks are variables (`PS2CLK`, `PSXCLK`): 4/3 on a System 256, 3/2 on a Super 256.
- Left out: their audio rewrite, bezels, Raw Input/evdev, the Qt windows, the retail DEV9's removal (it is
  bypassed while an arcade game runs), the GunCon binding list cut down (Crux2's are kept), the RPC and IRX
  name tables (debug only), the patch list's enabled-by-default change.
- Crux2's: the board's 128 MiB RAM is allocated per arcade game (PCSX2x6 added it to every game's IOP block);
  the dongle, card, gun ports, BIOS and Extra Memory go in an unsaved layer of the game (PCSX2x6 wrote them into
  the user's settings); the arcade BIOS is `[Arcade] BIOS` or the first COH-H one in `bios/`; DEV9's DMA sizes
  are bytes (PCSX2's b67a81f, after PCSX2x6's base); `ps5_arcade.cpp` gives the JVS controls their defaults;
  the GunCon's Shoot Offscreen is a reload on every gun board; a second gun's aim reaches the board through
  `usb_lightgun::SetPortPointer`.
- Played on a console (v1.0.26): NM00026, a System 256 DVD game, with the System 256 BIOS, its dongle and
  per-game `boot.elf`: boots, plays, coin/Service/Test, the service menu's settings kept (`sram.bin`), the
  game's own settings. A System 246 BIOS (32 MB) stops a System 256 game (a message says so).
- Still to check on a console: a CD and a hard disk game; a gun game with the motion sensor and with a Move; a two-gun game; a fighting and a
  driving game's controls; coin, Service, Test; a state saved and loaded; a PlayStation 2 game afterwards
  (nothing of the arcade left: `g_arcade_active` false, clocks back, the user's memory cards and USB ports).
- Not done: a Big Picture page for the JVS bindings (they are in `[JVS]`; the defaults are written once), the
  drum (Taiko) sensors have no default buttons, the touch panel games' touch.

## Texture upscaling by RTE (2026-12-07): 4x and 6x shown on a console

- RTE `f562643` (2026-12-29): `Backend::prepare`, called where Crux2 makes RTE (the first VSync, or a changed setting):
  Real-ESRGAN's weights are unpacked there (24 ms on a PC) and not in the first image's frame. Not run on a console.
- FSRCNN and Real-ESRGAN (2026-12-12, RTE `4f39051`; not run on a console in Crux2): Texture Upscaling Filter
  gains FSRCNN (3) and Real-ESRGAN (4); new FSRCNN Precision (`TextureUpscaleFp16`, Half by default) and
  FSRCNN Loading (`TextureUpscaleSpread`, Edge-Keeping First by default), OGBox's defaults from its console
  runs (builds IM, IN, IO). The spreading is RTE's own now (`Config::spread` in `TextureScheduler`, made for
  this): the edge filter's image first, the network's in its place in frames that make no new image, within
  2 ms of GPU time a frame by RTE's learnt costs; Real-ESRGAN one network at a time over several frames
  (sources up to 512 x 512; larger keep the edge filter's). The upgraded image comes through the same
  eviction hook (`hooks.evicted` shows the entry's own texture, its next draw takes the new image), and
  `canMake` is asked before each network step, so PCSX2's render pass is ended first. Both keep alpha from
  the edge filter, so `alpha_minmax` stays true. PCSX2's device enables `shaderFloat16` through
  `VK_KHR_shader_float16_int8` where offered (`GSDeviceVK::PS5Float16`; PCSX2 asks for Vulkan 1.1);
  nothing of PCSX2's uses it. The 10 s line adds the measured frames' GPU total and longest, and with
  spreading a second line (redone, could not be, networks, the learnt cost).
- Checked on the PC: RTE's scheduler test (the order, the budget, a network let go when its texture
  changes, a refused one) and its backend test on lavapipe (Mesa main): FSRCNN and Real-ESRGAN spread at 4x
  end as the same images as made at once, against the references (all 8 suites; gcc, clang `-Werror`, the
  sanitizers); the title builds (identity `fbac5c558c03fbf8`); host tests, the crawl and the inventory (the two
  new rows and the filter's two new choices blessed); the release check (288 files).
- To check on a console: FSRCNN and Real-ESRGAN at 4x and 6x (the `rte:` lines: `redone by`, the network's
  ns, `let go`); no flicker when an image is replaced; frame times while an area loads against Edge-Keeping;
  `rte: ... FSRCNN yes, in half precision` in the caps line; a save state and a game change with a network
  in flight.
- Flat textures with Real-ESRGAN (2026-12-12, the owner's boot log of build 71cc5f763f037d44, SLUS-21423 at
  6x and 4x): about half the textures redone in the first minutes, then every network let go (`networks N
  begun, N let go`, 0 redone) while 200-600 textures a window came back `reused`: PCSX2's hash cache drops
  an entry unused for 30 frames and makes it again (a new RTE object), and RTE let a network go when its
  object went. Also 34 textures of 1024 x 1024 and 43 of 512 x 726 were over Real-ESRGAN's 512 x 512 and
  kept the edge filter's image, and the learnt cost swung from 13 to 1946 ns (tiny steps measured with the
  game's work before them). RTE `7a0f59e`: a network belongs to its edge-filter image (kept while that is;
  the last layer and the image wait for an object of its texels, let go after 600 frames without one);
  layers in row bands with `vkCmdDispatchBase` (sources up to 1024 x 1024, 256 MiB of activations, one
  network at a time); the cost learnt only from steps of 256 Ki layer texels and more. Checked on the PC:
  RTE's tests on lavapipe with validation (a banded network gives the same bytes as one recording; a
  network outlives its object in the scheduler test). On the console (2026-12-12, the owner's boot log of
  build 4bdd373ae11c1df6, SLUS-21423 at 6x, 4x upscaling): 75 to 185 redone a 10 s window, 0 let go while
  playing, the cost steady at 11.9 to 12.6 ns, 1% low 59.3 a second. Left: one RTE frame of 54.6 ms (a
  present of 450 ms) when the first two 1024 x 1024 networks began at the loading screen (the build before
  had the same, 40 to 43 ms): the first layer was recorded whole in netBegin, and the edge filter's
  4096 x 4096 image is made in one go too. RTE `a28ca56`: `netOpen`, the first layer in netWork's bands
  (the scheduler counts 34 layers). Checked on the PC (lavapipe, validation: 0 messages, the same bytes as
  one recording). Not run on a console. RTE `c719d1f`: the edge filter's first image in row bands too
  when its cost is over `spreadMs` (`partOpen`, `partWork`, then `make` with the part for the other
  levels; one at a time; the game's texture shown till then; let go after 600 frames without an object
  of its texels); the 10 s log has `rte: N large images begun in row bands (N let go); the edge filter N
  ns a texel`. Checked on the PC: every level the same bytes as one recording for EdgeLanczos2, Lanczos3,
  Easu and Xbrz, validation 0 messages, the scheduler test. Not run on a console: how long a large
  texture shows the game's own image (4096 x 4096 at 4 ns a texel: about 34 frames, half a second) is
  to be seen.
  The owner's boot log of that build (2026-12-12, c09336daa912867f): the loading screen's RTE frame 1.83 ms
  (was 54.6), 7 large images in bands, none let go; Real-ESRGAN 81 to 174 redone a window; 1% low 59.3,
  0.1% low 41.2 a second. But the layer's cost was never learnt (-1.0 all run: no frame of bands reached
  256 Ki layer texels), so Real-ESRGAN kept the 25 ns guess (about twice the 12 learnt before), and the
  edge filter's cost swung from 0.2 to 38 ns, FSRCNN's from 4 to 114. RTE `630e615`: costs learnt from the
  sums of frames (1 Mi texels each). Checked on the PC (both learnt from sums of small frames in the
  backend test). Not run on a console.
- Keep Improved Textures (2026-12-12, `TextureKeepImproved`, off by default, OGBox's build IP): each
  Real-ESRGAN image's level 0 is copied to a host buffer in the frame that made it, handed to
  `GSTextureReplacements::SaveImproved` once the frame's fence passed (`PS5DeferCleanup`), and written as a
  PNG under PCSX2's replacement name on the replacement worker thread (`.part`, then renamed), once a name;
  `PS5Extras::SavedTexturesFolder` picks the folder (a USB drive holding it, else the first drive, else
  the title folder; never a share). At the game's start the folder is read after the pack (a name in both
  is the pack's) and, without a pack, precached; replacements are not RTE's, so they are shown as they
  are. Replacement loading's gates go through `GSTextureReplacements::Loading` (Load textures, or this).
  Checked on the PC: it builds; nothing of it runs here. To check on a console: Real-ESRGAN at 4x with it
  on, a minute of play, then the game again: `saved textures: ... N there, N of them read`, the textures
  sharp at once, fewer `networks begun`; the files on the USB drive.
- The quick menu's pinned actions for a game (2026-12-12): the picture presets wrote the game's own values
  after `closeOwn()` (the crawl, after the rows of 2026-12-11 and 12 moved its walk); a game's action now
  runs with them open. Crawl and host tests pass.
- Not done: xBRZ is not offered (PCSX2 has no point-filtered-texture
  signal at the hash cache, and OGBox's run found little for it).

- Second console run (test build 661fe26f29e30179, five games at 6x, Edge-Keeping): visibly sharper than 4x
  (the owner). Held 658-2047 MiB; one game (SLUS-21351) filled the 2 GB budget and evicted 1-33 images every
  10 s. Every game's images were let go at its close ("let go with the game"), the next started at 0. The
  remaining "failed" equal the "too small or large" count (0-3 every 10 s): size, as suspected. GPU 0.01-2.17 ms.
  Open: in SLUS-21351, automatic quality stepped down 9x -> 7x (speed 83%, graphics chip 100%) while RTE made
  about 140 images in each of two 10 s windows; whether RTE caused it needs the game with upscaling Off. The
  largest free run of direct memory fell from 7.6 to 5.4 GB after that game and came back to 6.4 GB (RTE makes
  one allocation an image, about 1000 there): a sub-allocator if it keeps falling over long sessions. The
  default stays Off: the owner's preference (enhancements are the user's choice) against rule 7's 2026-11-28
  decision, asked 2026-12-07.

- First console run (test build 74303bbe6bf0f660, 2026-12-07, two games at 4x): images made and shown (up to 61
  and 133 at once), all three filters and changing them while a game ran, GPU 0.01-0.86 ms in a 10 s report,
  244 and 591 MiB held, nothing evicted, a clean exit. Found: the second game started with the first's 160 MiB
  (RTE was not let go between games), the log doubled RTE's own `rte: rte:`, and 2-27 "failed" every 10 s in
  one game, most likely textures under RTE's 16-texel floor (the game made 8 x 8 ones). Not known: how it looked,
  and the frame rate against Off (no run without it to compare).
- Next test build (661fe26f29e30179): 6x (RTE `e3bcec4`: level 0 and two halvings, 6x, 3x and 1.5x, none the
  game's size; 2 GB budget; a texture over 2048 at 6x gets 4x), a 4-texel floor (`minSide`), RTE let go when a
  game closes (`Crux2RteGameClosed`, beside the pool purge), the doubled prefix gone, and a count of new textures
  too small or large in the 10 s line. RTE's tests on lavapipe: 6x against the CPU references (largest
  difference 1); its plan against OGBox's for 619080 cases, 0 differ (2x and 4x unchanged). Lavapipe from the
  distribution (Mesa 25.0) fails 16 of the BC block comparisons before and after the change (README: none on
  Mesa main).

- RTE (Runtime Texture Enhancement, `vendor/rte` by `ps5/tools/fetch-rte.sh`, pinned at `e3bcec4`, now `4f39051`) on the hash
  cache: `GS/Renderers/HW/GSTextureCache_RTE.cpp` in the patch, following RTE's audit of Crux2
  (`docs/phase0-audit.md` sections 4 and 7 in RTE). Settings > Picture > Graphics > Texture Upscaling (Off, 2x,
  4x, 6x; `[EmuCore/GS] TextureUpscale`), its filter (`TextureUpscaleFilter`: Edge-Keeping, FSR 1, FSR 1 +
  Sharpening) and sharpening (`TextureUpscaleSharpness`). Off by default until a console shows it (rule 7).
- How: an entry the hash cache makes for its own RGBA8 texture of one level becomes an RTE object (its key the
  HashCacheKey folded to 64 bits); each draw that samples it touches it (`GSRendererHW`, after `LookupSource`,
  with CLAMP's WMS/WMT as RTE's clamp bits); at VSync, before the present, RTE records the due images into the
  frame's command buffer after its draws (the render pass ended only on a frame that makes one), and a touched
  entry whose image is ready shows it through a `GSTextureVK::Adopt` wrapper, as `InjectHashCacheTexture` swaps
  a pack's texture in (`m_src.SwapTexture`). The entry keeps its own texture (`rte_native`); RTE's budget
  evicting an image, the entry leaving the hash cache, a pack's texture arriving or the setting changing puts
  it back first. RTE's retired objects go through `GSDeviceVK::PS5DeferCleanup` (the frame's fence); turning
  it off or changing the filter submits and waits once, then RTE frees what it holds.
- Left out on purpose: mipmapped entries (RTE puts its larger levels above the game's level 0, which PCSX2's
  explicit LOD would read as the game's level 1), paltex (UNorm8) entries, packs' textures, targets and
  depth (no hash entries), paraLLEl-GS (no texture cache), Lanczos-3 (it can overshoot the entry's
  `alpha_minmax`, which PCSX2's alpha test optimisations trust; Edge-Keeping and EASU clamp to the nearest
  texels).
- Checked on the PC: the title compiles and links with RTE; the inventory (three new rows, nothing lost) and
  the words check. Not checked anywhere: RTE's GPU work on PCSX2's device.
- To check on a console: the boot log's `rte:` lines (the device's caps, then every ten seconds images made,
  memory, GPU ms); textures visibly sharper in a 2D-heavy game and a 3D one at 2x and 4x; no wrong textures,
  flicker or missing ones as images arrive (a second after a texture first shows) and when the 1 GB budget
  evicts; frame rate against Off; turning it off and on, and changing the filter, while a game runs; a game
  with a texture pack (the pack wins); a save state loaded (the hash cache is emptied: RTE's entries go with
  it); draws through PCSX2's shader-side sampling (palette, region clamp), where the larger texture can
  shift the mip level chosen.
## From LWTS-Dev's pcsx2-performance (2026-12-10): fixes and disc speed built, untested on a console

- Taken: the EE recompiler's constant DIV (HI was 0xFFFFFFFF for a negative quotient), SIF1's TIE bit,
  SPU2's sample cache after a wrapped DMA write, `1 << TW` for a height in `GSTextureCache.cpp`, the
  texture copies' sort (a strict weak ordering, the preload first), the GIF FIFO-full return (accepted
  and charged apart), the emitter's r12/r13 bases, the Vulkan readback's barrier offset and invalidated range
  (every copy since the last Map), FXAA's flat-area exit and exact neighbour texels under Vulkan. Disc seek and read speed (`DiscSeekRate`,
  `DiscReadRate`, 1x by default) with the host wait logged under `CdvdVerboseReads`.
- The EE recompiler's small changes (same results, shorter code): `recDivideByConstant` for DIV, DIVU, DIV1 and
  DIVU1 with a constant divisor (checked against the division path for 4.4 million cases on the PC), ANDI 0xFF/0xFFFF
  as MOVZX and 32-bit otherwise, `recAddressToArg1` (an LEA for loads and, Crux2's addition, stores), the repeated LUI
  skipped, INC for a one-cycle block. Not taken: the text pointer at `fpuRegs.fpr[0]` (shorter cycle and FPU
  accesses, longer GPR ones: measure the code size first) and the 400-600% cycle scaling.
  All behind `[EmuCore/CPU/Recompiler] PS5LeanEECode` (on; read at each recompiler reset, logged as
  `EE: lean code on/off`).
- The owner's `profile all` run of SLUS-21423 (2026-12-11, build 46a41f91, the city): the emulation thread on a
  processor 96-98% of the time at 77-100% speed. Of it: EE blocks 30-33%, `recEventTest` itself 25% (the event
  test with the hardware it inlines: offsets +0xf72, +0xd56, +0x3e7, +0xb38 to disassemble on that build),
  `vifCode_DirectHL` 17% (PATH2 GS data copied to the GS thread, 6% of it in a system copy), the SPU2 mix 5%,
  microVU0 2-3%, IOP blocks 3%. The EE recompiler's share is the game's code: the shorter encodings cannot
  account for the load. To find: what in `recEventTest` costs a quarter of the thread.
- `recEventTest` read on a rebuild of that build (clang 23.1.8 07d1eed783f3, the same sources, PGO profile and RTE; only
  RADV's archive differs, so offsets move by a few bytes): both `recEventTest`s (iR5900.cpp's and iR3000A.cpp's, 67 KB
  each) are `_cpuEventTest_Shared` with the DMA handlers inlined. The hot offsets are VIF1's DMA: the chain tag's read
  (`dmaGetAddr`, `vif1SetupTransfer`'s TTE copy), VIF1_STAT/FQC from D1_QWC, the GIF unit's path checks, and
  `TESTINT`'s rescheduling of interrupts not yet due (stores to `cpuRegs.nextEventCycle`). Spread thin over the
  function: the event test runs very often, each time a little VIF1 work. Not wasted bookkeeping; no exact change
  removes it. What decides the fix is how often it runs and why: the `events:` line (2026-12-11), printed with each
  test window (a `profile all` run): event tests a second, those that ran no handler, ran the IOP, updated the
  counters, asked for the next one in 48 cycles for the IOP, scans run again at once, and the busiest handlers.
- The owner's run with the `events:` line (build 1f1891c8, SLUS-21423 at 180%, the city): 1.4-1.8 million event
  tests a second, 1.2-1.6 million of them running the IOP; VIF1's handler 2.8-3.5 million times a second (99.9% of
  all handlers), with as many scans run again at once (each tag's setup, under 4 cycles); the IOP's 48-cycle
  reschedules a few hundred, the counters 33 thousand. One event test for each VIF1 chain tag, about every 200 EE
  cycles.
- **Graphics DMA Batching** (`[EmuCore/Speedhacks] PS5Vif1Batch`: off, 256, 1024, 4096 EE cycles; 4096 by default
  since the owner's run of build d977d2db: SLUS-21423 at each size from the smallest up, four other games at 4096,
  nothing wrong seen): `PS5Vif1Schedule` (Vif1_Dma.cpp) takes the place of vif1Interrupt's two plain
  `CPU_INT(DMAC_VIF1, g_vif1Cycles)`: while a scan's debt plus the tag's cycles stays under the limit, the cycles go
  into the debt and the next tag runs in the same scan (CPU_INT's under-4-cycles path); past it, the next VIF1 event
  is scheduled for the tag's cycles plus the debt. The debt is cleared at each scan's start: a batch that the scan
  ended (the DMA's end, a stall, a GIF path wait scheduled by its own CPU_INT) is not charged, so such a DMA ends up
  to the limit early. VU waits, GIF path waits and stalls keep their timing. To check: the `events:` line's event
  tests and VIF1 handlers a second, the EE %, and the game's look, at each size.
  In that run SLUS-21423's first two runs (the smallest sizes) fell behind for a few seconds (a `slow:` line at
  85%, EE 100%); the last two (1024, 4096) held full speed (100% on average, 1% low 59.7 fps). The boot log did not
  say which size each run had: the boot log's `emulation:` line at each game's start now names the EE cycle rate,
  cycle skip, batching and Lean EE Code. Still unmeasured: how much EE time it saves (a `profile all` run's
  `events:` lines, Off against 4096).
- To check on a console: FXAA on (edges, the picture's border); a game that reads the GS back (readbacks
  in the boot log's perf lines); a game's loading at 32x seek against 1x; one game that streams while playing,
  from a share, with the wait in the log; a PS2 game at 1x as before.
- Left for later: the fork's `GetMemUsage` (format size and mipmaps counted; Crux2's memory budgets
  would need measuring again), the texture fetch before the ROV interlock (behind a default-off setting,
  measured at 6x), the "cached" disc speed on Crux2's disc cache with a budget (not the fork's whole-image
  allocation), the IOP RAM shrink (about 120 MB if the shared mapping is committed: read the boot log's
  memory lines first; every IOP DMA must wrap), VU1 clock and fast graphics DMA.
- Not taken: the fork's ordered alpha test (Crux2's ROV already covers it), its NVIDIA-only barriers, the
  adaptive texture cache, EE above 300%, the disc worker delay HLE, the CHD reader rewrite, its save state
  record.

## SCES-53247 at 60 fps (2026-12-29): runs on a console

`ps5/package/resources/game-fixes/patches/SCES-53247_CBBC2E7F.pnach`, the first file of the game fixes. The owner
played it at 60 fps on a console; measured on a PC: 60 new frames of 60, the car's speeds and the race clock as at
50 Hz.

- The program unpacks itself at start and sets its video mode once, right after. A patch that only waited for the
  unpacked code lost that race on the console (50 Hz with the 480p picture registers). The patch now holds the
  unpacker's last jump until every line is in, and its lines apply only in a game started that way (a marker at
  0x337FA0), so turning it on halfway or loading a state made without it changes nothing.
- One hard crash into trees drops about 14 frames once at EE cycle rate 100% (7 at two steps more).
- Not tested: split screen, replays, sound, the title fetching the file from GitHub (the first there is to fetch).

## Less CPU and GPU work, measured on a PC (2026-12-29)

Measured with this code in a PC build (software Vulkan, a free BIOS), in SLUS-21672 and SLUS-21376 with progressive
scan on. None of it has run on a console yet; there, compare `gpu` and the `GS`/`EE` threads in the boot log.

- **Double half clear** (`GSRendererHW::DetectDoubleHalfClear`): SLUS-21672 clears its depth buffer in two halves with
  one draw, every frame. The lookup at the half point found the buffer being cleared and took it for another one, so
  the clear became four full-screen copies (depth to colour and back, and through a temporary Z). Stretched pixels a
  frame at native: 900,552 -> 38,662. The pictures are identical. To check on a console: `gpu` in SLUS-21672 upscaled.
- **`ClearGSLocalMemory`**: 27 clears a frame there are wider than their buffer (640 pixels, FBW 1 to 4) and went pixel
  by pixel over the same pages up to ten times. Each page is filled once now. The GS thread's CPU time in a song:
  10.6 -> 7.9 s over 1,200 frames. 27,500 clears compared with the old code over all 4 MB: no difference.
- **`spu2Mix`**: about 30% less time in the mixer (every game): interrupt addresses worked out once a tick, the volume
  slide check and the memory pointer without calls. Sound output, SPU2 memory and voice state hashed against the old
  mixer every 500 ticks in six runs (about 4 million ticks): identical.
- **Long comparison with plain PCSX2 at the pin** (software renderer, 480p, same buttons): SLUS-21376 identical in 44
  shots over 26,400 frames from power-on and 24 shots over 3,600 frames of play. SLUS-21672 over 12,000 frames:
  identical in all 40 shots with Graphics DMA Batching off; with it on (the default) both draw correctly but the
  game's timing shifts slightly from about frame 3,900, so the stage camera ends up elsewhere.
- SLUS-21376's load is its drawing (3.9 million pixels a frame at native, more than half blended in the shader). Its one
  full-screen copy a frame is needed: a screen effect reads the picture it draws on.

## Firmware 14.00 to 14.42 (2026-12-28): the title runs on 14.42

- Issue 33 (2026-12-29): v1.0.30 starts and runs a game on 14.42. No log yet, so the helpers are not confirmed.
- Issue 33's broken menus (SLUS-21672, both renderers): Graphics DMA Batching. Reproduced on a PC with this code and a
  free BIOS: right at Off and 256, scrambled at 4096 (the default). The game masks PATH3 (`MSKPATH3`) to send textures
  in step with VIF1's drawing, and a batch ran past the point where the GIF would have sent the next one.
  `PS5Vif1Schedule` now does not batch while PATH3 is masked, nor for two frames after the last mask; on the PC the
  pictures then match batching Off. On a console the game looks normal at 4096 (the owner,
  2026-12-29). To check there: that SLUS-21423 at 180% keeps the gain (if it masks PATH3 too, it no longer batches: the `events:` line's VIF1 handlers a second).

- **The payloads' startup code** knows 14.20 to 14.42 now ([`patches.md`](patches.md)); 14.00 and 14.10 it knew.
  The addresses are upstream's, not checked here; the host tests run the startup code with 30 versions. The entries for older firmware are unchanged; the search for
  the IOMMU is gone on every firmware, so the helpers have to be seen working again on an older one too.
- **Random addresses**: kstuff (up to v1.06) does not turn address randomisation off on 14.xx, so the title is
  loaded high up (seen in another title's log) and not at `0x400000`. Read through, nothing changed: the title
  is position-independent, the recompilers' area is reserved around wherever the title is
  (`ps5/common/PS5HostSys.cpp`), the addresses Crux2's recompiler code adds are loaded in full, and generated
  code calls only the title's own functions. `hostsys_test` passed 200 runs at random addresses on the PC.
- To see in a boot log from 14.xx: `memory: 590 MiB ... within reach of the title's code (title at ...)`, and
  `USB drives: sandbox elevation granted`.

## The driver's waits and its submit thread (2026-12-27, Mesa patches 0026 to 0028)

From Cemu-PS5 and OGBox (see `ps5/patches/mesa-27/README.md`); on the PC the wait test fails on the old driver and passes on
the new one. OGBox has run all three on the console, and
Crux2 on 2026-12-28 (build fcdb255ba418776e: SLUS-20587 at 4x for 3.2 minutes, SCES-53247 at 8x and 7x for 2.7): no crash or
hang, both driver threads on 0xc0, closed cleanly. No log of Crux2 shows the race itself (0026).
- Speed: the DRAW thread's load for the same work is unchanged (13.5% per 1,000 items a frame in SLUS-20587, as in build
  3842bc8046f9715e); its 93% on average, 98% before, is heavier scenes (6,800 items a frame against 6,050; the thread is full
  at about 7,500 to 8,000). In SCES-53247 AGC took 1.7 s of 10 s with the GPU at 100%, now off the DRAW thread.
- **Still to check**: longer play in more games, and SLUS-21376 at 6x or 7x with the GPU at its limit.
- **To look into**: `VMManager::SetEmuThreadAffinities` sets the processors of the whole process at a game's start. On FreeBSD
  that moves threads already pinned too, so the driver's recording thread (and now the submit thread), pinned when the
  device is made, may sit on 10-12 in a game and not on core 3. Not verified on the console.

## SLUS-20587: the drawing thread is near its limit (2026-12-25)

At 4x with blending medium: 79% of full speed on average in the owner's (slower) profiling run, the GS draw thread 96-100% busy;
with the new profile (build 3842bc8046f9715e, 1.9 minutes) 98%, 8 s under 95%, the draw thread 62-95% busy and the GPU about 62%.
About 3,000 to 4,600 draws a frame, nearly all of them a draw call of their own in the ordered view. Heavier scenes may still
drop: the draw thread, not the GPU, is where to look.

## Automatic GPU Tuning (2026-12-25): the main part measured on a console

- **Why**: in SLUS-21376 almost all of about 4,100 draws a frame are ordered view draws, and at 6x they did not fit in 16.7 ms.
  A PC cannot say what the console's chip does faster: so the title measures (`ps5/frontend/ps5_gpu_tuner*`).
- **Measured on the console** (the owner's log of build `eb4f53f`, 2026-12-25; SLUS-21376, 6x, GPU time a frame, 16 comparisons each,
  each on top of those kept before it):

  | Way | With | Without | Faster in |
  | --- | --- | --- | --- |
  | pixel shaders on all 36 compute units (Mesa patch 0025, bit 0) | 17.67 ms | 17.68 ms | 7 of 16 |
  | ordered view draws not binned (0025, bit 1) | 16.90 ms | 17.58 ms | 16 of 16 |
  | textures, palette and fog before the ordered view's lock (`ROV_LATE_LOCK`, tfx.glsl) | 11.11 ms | 16.72 ms | 16 of 16 |
  | ordered view shaders in waves of 32 | the game was closed first | | |

  And on top of the shorter lock (the profiling build of `0bef6dd`, 2026-12-25; the same game and resolution, another scene):

  | Way | With | Without | Faster in |
  | --- | --- | --- | --- |
  | ordered view draws not binned | 9.16 ms | 9.27 ms | 6 of 16 |
  | ordered view shaders in waves of 32 | 11.22 ms | 9.11 ms | 0 of 16 |

  No hang; the driver's submissions no longer waited for the GPU (`agc_ms` a window from 2,188 to 12).
- **So now**: `[EmuCore/GS] PS5GpuTuner` (Graphics) is on by default. The shorter lock is used in every game (not in a shader that
  samples its target); all compute units and waves of 32 are dropped; binning is still measured once a game, after 300 pictures
  in a row at 60% GPU or more with ordered view draws, for about 15 s, and unbinned kept when the middle comparison is 1.5% faster or better and 12
  of 16 agree. Results by serial in `<cache>/gpu-tuner.txt` (delete it to measure again; its header's number goes up when a
  way changes: it did here, as binning was measured without the shorter lock). Off, everything is as upstream has it.
- **Checked on the PC**: `ps5/tests/driver` (nothing chosen: the same commands as before; each choice writes its registers only), `ps5/tests/rov` (the shorter lock: the same colour and depth in every pixel on
  lavapipe), `ps5/tests/gpu_tuner_test.cpp` (the measuring, against made-up chips with noise and scenes changing).
- **To check on a console**: that the picture is the same with it on and off (the log cannot say; SLUS-21376, SLUS-21613, SLUS-20587 and SLUS-20827 have run with it, without a hang). (The results are read back at the game's next start: seen in
  the owner's log of 2026-12-25). If the GPU hangs, the last such line says which way was being tried;
  the title does not try that one again in that game.
- The wait's `s_sleep 0xffff` is right: from GFX10 on, leaving the lock wakes the waiting waves (Mesa's POPS notes).

## Ubershaders (2026-12-31): on by default, work on a console

- `[PS5] UberShaders` (System, PlayStation 5), on by default (the owner's rule: what works on the console), read when the graphics device is made. `GSDeviceVK_Uber.cpp`: a
  draw whose pipeline is not there is drawn at once with `tfx_uber.glsl`, which is `tfx.glsl`'s pixel shader with the selector read
  from push constants; its own pipeline is compiled on a thread and takes over. The general pipeline is put together from
  parts made in advance (`VK_EXT_graphics_pipeline_library`): vertices, pixel shader (a kind, by target format and
  whether depth and stencil are tested), blending. A game's list of pipelines is compiled on that thread too, no longer 3 ms a frame.
- What it doesn't take goes the old way (Fast Shader Compilation): the destination alpha test by primitive number (`PS_DATE` 1 to 3), and a draw whose
  part is not ready, which is then asked for.
- **After a change to `tfx.glsl`'s pixel shader** (a new PCSX2 too) `tests/uber` fails until `tfx_uber.glsl` has the change and `make_shaders.py` its new sum.
- **Measured on the PC**: made-up draws equal to their own shader's, but for a float's last bit in the hardware blends' factors; 20 scenes
  of three games with the ordered view, drawn with the general shader only and with the switch to the own one: 388 pictures, none different (six of
  the scenes also with mixed blending or at 2x; not at 6x). (It found one mistake: a division the optimiser makes a multiplication in the own shader; mixed blending showed the last bit.)
  With the console's RADV on no GPU: joining the parts takes
  0.01 to 0.1 ms, where the driver alone takes about 15 ms for a pipeline and the shader's translation about 7; all parts are
  made in 5.4 s at the first start and come from the cache in under 0.1 s later.
- **Time lost to new effects** (the same RADV, null GPU, the PC's processor; three games, 2.5 minutes of play each at 60 a second, nothing cached, the
  save's loading left out): with Fast Shader Compilation alone 195 new effects, 17 frames that lost over 16.7 ms, the worst 312 ms; with
  ubershaders none over 16.7 ms, the worst 4.4 ms. At the very first start the parts take 5 to 8 s, and what appears until then still waits (up to 306 ms as a save loads).
- **On a console** (2026-12-31, build 1f1db13b5d33f6a4, SCES-53247 at 7x, 4.5 minutes on and 7.2 minutes off, not the same races): 195 new effects drawn at once
  (0.4 ms at most), none waited, no crash; but the GPU was full for 48 s with it on and 4 s off. Found: `PipelineSelector` was compared bit by bit
  with its four bytes of padding, which a copy does not keep, so a pipeline compiled behind was often not found to be the draw's that asked. The draw stayed with
  the general shader (52 of 94 effects in a run on the PC; none since it is compared by its fields). Fast Shader Compilation's thread hands
  its pipelines over the same way: there the optimised one was thrown away and the quick one stayed. The saved lists held doubles
  for the same reason (695 of which 236 different). The log says at the end how many are "still with the general shader" and
  how many optimised ones are "in use".
- **On a console with that repaired** (2026-12-31, build 262970c37f1856f0): SCES-53247 at 7x, 3.5 minutes with ubershaders: 100% speed, under 95% for 3 s,
  no stretch with the GPU full; none left with the general shader. 3.2 minutes without: 99%, 4 s, 10 of 10 optimised pipelines in use. SLUS-21376 at 6x, 4.4 minutes with: 99%, 3 s.
  Only 3 effects were new in these runs (the rest came from the games' lists).
  The GPU's share is in the log only for slow seconds: how much lower it is at full speed is not known.
- **From nothing on a console** (2026-12-31, build 33950ddf6e9597c2, the shader caches and lists deleted before; SCES-53247 at 7x, SCUS-97399 at 6x and 7x, SCUS-97481 at 4x,
  SLUS-21613 at 6x to 8x; 26 minutes of play): 762 new effects drawn at once, 0.04 ms on average, 3.8 ms the longest; none waited, none failed, none left with the general shader at the
  end. Their own took 16.2 ms each, compiled behind: what the draws would have waited. 100% speed on average in all four games, under 95% for 3, 4, 4 and 12 s.
- **The parts on three threads**: two helpers take from the parts thread's list while no game runs; they stop when one starts. On the PC
  4.6 s become 2.2 to 2.7 s. On the console only 16.1 s became 13.7 s, in the run above: a game was started 6 s in, and the helpers had made 12 of 100 (the longest took 7.8 s, 2.7 s with one thread).
  Not known yet: how long it takes when the interface is left alone.
- **To check on a console**: the same with ubershaders off, from nothing, to compare. Turning them on changes the pipeline layout, so the driver
  compiles its cached shaders once more.

## Less work in the hand-overs between the EE, VU and GS threads (2026-12-24): measured on the PC, lower on the console

The owner's run of build `fa8333a`: the EE, VU and GS threads' usage all lower (no figures taken; no `profile all` yet).
Found in a console profile of SLUS-21423 (`profile all`, before Graphics DMA Batching) matched with a rebuild of the
logged version. The emulated results are the same, so there is no setting.
- **Reads held up by a narrower write**: LLVM turns `reg |= 0x200` on a 32-bit register into a one-byte `orb`; the
  whole-register read after it must wait for the cache. `vifCode_DirectHL<1>`'s hottest instruction (half of its
  listed samples) is that wait. Off for the whole program: `-mllvm -combiner-reduce-load-op-store-width=false`
  (build.sh and, for the LTO code, link-title.sh). `recEventTest` had ten such places, now one.
  `Gif_Path::ExecuteGSPacket` and `FinishGSPacketMTVU` build the packet record in a local copy for the same reason.
- **Locked instructions and shared cache lines for each packet**: `Gif_Path::readAmount` (added to by the EE or VU,
  taken from by the GS) is two counters with one writer each; the producers and consumers of the VU and GS rings keep
  the last position they saw of the other side and look again only when it isn't enough (`s_ReadPosSeen`,
  `m_read_pos_seen`, `write_pos_seen`). Save states keep their layout.
- **The VU thread is not woken for each VIF unpack** (`KickLater`, MTVU.cpp): the program's own kick does it, `WaitVU`,
  or 1024 words waiting. That locked instruction was `VIF1transfer`'s hottest place.
- Small packets are copied without a call into the system's `memcpy`.

Measured on the PC (a 4-processor virtual machine): the whole core with PCSX2's null renderer and a test program of
our own (small direct packets; VU1 geometry; both), each thread on a processor of its own, the runs in random order,
the old build against itself as the control. Processor time for the same work, 32 rounds, median: geometry EE -27%,
VU -27%, GS -31%; mixed EE -37%, VU -31%, GS -24% (the control: 3 to 9%). Small direct packets, 10 rounds: EE -56%,
GS -80%. These scenes are nothing but packets: a game gains less. The GS figures are the packet side only, not
drawing. The same checksums and the same hash of everything sent to the GS (4.2 million packets) with MTVU on and off,
Instant VU1 off and EE cycle skip 2; 120 runs, three at a time, without a hang.
- Tried and dropped: comparing 16 bytes at a time in the manual-protection check (no gain that could be told from
  the noise).
- To check on a console: `profile all` in the same scene of SLUS-21423 before and after (vifCode_DirectHL, VIF1transfer,
  recEventTest, GSState::Transfer), and that MTVU games run without a hang. The new profile (`406b1522964e`,
  2026-12-25) is of this code.

## From LWTS-Dev's pcsx2-performance, second look (2026-12-15): three taken, untested on a console

The fork's 2026-12-13 checkpoint, Preview 2 and Preview 3 (base PCSX2 `a81f1aa`, 189 commits before the pin).
- **Taken**: `recPMADDUW` (iMMI.cpp) with rs or rt `$zero` (their inputs not allocated, so EEREC_S/T named
  stale registers): HI:LO alone is summed; the shuffles checked against the instruction for a million random
  HI:LO on the PC. **Wait Loop Detection With Shifts** (`[EmuCore/Speedhacks] PS5WaitLoopShifts`, on (the owner's decision of 2026-12-15), with
  WaitLoop; logged `EE: wait loops with shifts`): PCSX2's one-block wait-loop scan (iR5900.cpp, StartRecomp)
  also takes SLL/SRL/SRA, the doubleword and variable forms, with the scan's own reads/loads rule.
  **Complete Frames Without Deinterlacing** (`[EmuCore/GS] PS5CompleteFrames`, on (the owner's decision of 2026-12-15); logged `GS: complete
  frames`): `PS5FlushPrimDraw` notes opaque, unconditional, textured single sprites at least 400 rows tall;
  `GSRenderer::PS5UseCompleteFrame` skips the deinterlacer after eight alternating fields in which one covered
  the displayed buffer (Automatic only, FFMD 0, one circuit, no scan mask or MAGV, the same layout); the MAD
  history is cleared at each switch. To see on a console: a game that renders full frames in interlaced
  mode (sharper, no shimmer), one that renders real fields (no change), a menu to game switch; and for the
  wait loops, EE % and a game's behaviour with it on.
- **Not taken**: the EE/IOP, VU, VIF and GIF rewrites (their own six-game run: no gain, some scenes 5-8%
  slower; the VIF and GIF batching sits on their rewritten code), XeFG (D3D12, Intel), GS banks (no game
  uses them), the 480p presets and display fit. Left for later: the checkpoint's wraparound and queued-state
  fixes, each to be pulled out of the rewrite and checked against the pin; early readback submission.

## Code read-through for bugs (2026-12-13): two rounds fixed, untested on a console

Nine areas read by separate readers (network, `bp_pcsx2.cpp`, host and platform, input and audio,
PCSX2 core patch, settings and quick menu, storage and shares, graphics port, library and drawing);
each finding checked against the code before it was fixed. Checked on the PC: host tests, the
interface crawl and inventory, the shots run, the compute-effect and shader-preset tests, the build.

Fixed, to check on a console:
- Storage: a restore refuses a game start while it runs, and a restore's row refuses while a game is
  starting (`PS5Backup::Restoring`); a card put aside is copied when it is on another drive (EXDEV);
  a backup missing a memory card file fails instead of finishing as whole; SMB and FTP `StoreFrom`
  move the old file aside to `.old` instead of deleting it first, and put it back if the rename fails;
  SMB takes ENOSPC/EDQUOT/EROFS/EFBIG/ENOTEMPTY as the server's answer, not a lost connection; share
  listings drop names that are empty, `.`, `..` or hold `/`, `\` or control characters; `writeShares`
  moves the old file aside before renaming; extracted pack files unlink the target before the rename;
  `PosixFiles::List` fails on readdir/stat errors; pack copies are fsynced before the rename; the
  disc-image encoders wait for their workers before freeing codec state.
- PCSX2 core: CASMode clamp includes NIS; `RenamePath` no longer unlinks `new_path` when a rename that
  succeeded fails its size check; `OpenCFileTryIgnoreCase` fills `Error` on its retry; the two-block
  wait-loop detection rejects a loop whose load writes a register the iteration read (a list walk).
- Interface: the quick menu hands the game's Own layer to the settings instead of closing it; the pages
  cache key includes the game and the quick menu builds pages for the running game; GreyBars per game
  is read for the running game (`greyBarsNow`; it opens the game's own settings once a run to read it)
  and a PS5UI combo reloads the options; the fingerprint after a pinned action is taken with Own open;
  changed OneGame rows use `gameHasOwn`; arcade games counted on their own; focus kept by id on a
  rebuild; the disc chooser restores the library's place; shelf focus kept by name; leaving a quick
  view by hand restores its sort (changed in round 2); the quick view in the shelves key; a quick view's
  empty part marked (changed in round 2); hide applies to every disc of a set; the wallpaper index is checked.
- `bp_pcsx2.cpp`: an update ready during a game installs after it; `--exit-after-game` uses `quit()`;
  failed reads (texture-pack switch, cheats) no longer overwrite the file; a thin wallpaper scales to
  at least one pixel; disc art is asked for only when it is fetched.
- Host and network: `ReadWantsUSB` and `ReadLogAlways` read the data folder's ini (before elevation
  only `/data/crux2` can be seen); a failed settings save is retried after the delay; `ps5px_notify`
  uses a local buffer; covers over 16 MiB are dropped (the size is known only once received); the
  update download checks its limit and its cancel while it arrives; the pack list is cached only when
  it holds packs; the recommendations stamp is written after a good fetch; a waiting web connection
  that hung up is closed.
- Input and audio: music turned off releases it even while a track loads; the game mix-in tail is set
  once; the Move's trigger and buttons are given with no controller 1; a failed USB rumble write waits
  0.25 s before the next try; a USB pad that cannot be opened is not tried again while plugged in; a
  failed `scePadRead` closes the handle.
- Graphics: all seven luma levels are made (the pyramid pass writes all of them); paraLLEl-GS's
  picture textures go back to the device on a device rebuild; shader presets: inactive members of the
  wrong type get no semantic, and writes stay within the bound-checked size; the final pass's layers
  are transitioned from their real layout (a write-after-read wait), not from Undefined.

Round 2 (the round-1 changes reviewed, and the parts round 1 did not read), fixed, to check on a console:
- Round 1's own changes: the running game's GreyBars is read from its INI alone (`ownBoolOf`), not by
  opening its settings (no hitch at a game's start); `Restoring()` covers only the card phase, and the
  restore's stop also sees a start that is asked for (`PS5BootPending`); leaving a quick view by hand keeps
  its sort, "All games again" restores the one before; quick views write "." for an empty part again
  (older builds read them), "\x01." for a lone "."; a USB pad that failed to open is tried every 5 s;
  a leftover `.old` is put back when its file is missing (SMB, FTP, shares file); extracted pack files
  move the old one aside; the update download's limit says 413 ("larger than an update can be");
  `RenamePath` puts the aside back when neither path is there.
- Memory cards and updates: one busy state for changing a card, the card sync and a restore; the sync's
  console-side reads and writes go through `PS5Cards::Guarded` (the write guard a game start waits on);
  exporting a card goes through the same checks and uses the place list that was shown; a download is
  refused while `.update/journal` waits for `Recover()`.
- Modules, fixes, network: a native module is written with `WriteWholeFile`, compared by its bytes and
  loaded again when its file changed (a game with a module on a share reads it over the network at each
  start); the module loader checks every range it reads; a refused game-fix line keeps the file fetched
  before; `WriteOver` fails on fsync/close errors; interface addresses are copied by `sa_len`.
- Crash handling: SIGSYS and SIGTRAP are raised again after the report so the title ends; the report is
  claimed atomically, a second thread waits up to 10 s; the sampling handler keeps errno; the crash's
  settings save gives up if the settings lock or a save is in progress (`settings_file_busy`). Left: PCSX2's
  own INI writes take `s_ini_load_save_mutex`, which the crash save cannot test, and a crash in the
  allocator can still hang that save.
- PCSX2 core: soft dot-product fusion stops at the instructions analysed (blocks of one instruction);
  ACSRAM keeps its lock after a short read and closes its file; VU0 soft COP2 ops run under the soft MXCSR
  when the EE rounding is not the default (nothing changes at the default), and the add lane repair
  kernel restores the soft value; ACRAM bank pointers are saved in arcade states (older ones still load).
- GS and presets: a temporary source leaves `m_mip_sources` when it is deleted (a use after free);
  `PS5FreeStaleTargets` asks again before each free; `PS5FinalEnd` draws the picture the SDR way and
  turns HDR off when its layers' framebuffers are missing; the preset preprocessor counts `?:` depth and
  limits a macro's replacement.
- Smaller: the intro video's rows at the header's width; a screenshot never overwrites the 99th name of
  a second; a keyboard whose reads fail three times is opened again; the GS counters line clamps.

After the rounds, from a boot log (2026-12-13): an automatic backup begun when a game closed was still
copying the cards (61 files, 503 MB to a share) when the next game started and opened its card. The cards are
one set, so the stop is not honoured between them, and nothing saw a card written meanwhile. Each card is now
read again when its size or time changed while it was read; still changing after three reads, the backup is not
kept. Built and host-tested; the case itself (a game writing its card during the copy) is not in the host
tests, and nothing of it has run on a console.

Left, with the reason:
- Sio2 `transferBytes`: resolved on 2026-12-13 (see "Save states across PCSX2 versions" below).
- VIF1 batch debt dropped at the end of a chain (up to 4096 cycles early): a timing change that needs
  a console to judge.
- Cover fetches fall back to plain HTTP after any failure: the downloader reports TLS, DNS and connect
  failures alike (-1).
- NFS and FTP hold the share's lock for a whole transfer (SMB was fixed earlier): NFS can copy SMB's
  unlock; FTP needs a second connection.
- SMB/NFS reconnect throttle fails reads of open files for 15 s; `SetInUse` is one shared flag; USB
  pads: a transient Learn failure cached as "not a pad", licensed third-party pads detached from the
  console's service; the mic test's playback opens a second output port; card sync writes outside
  the card write guard; the clock if the TSC goes back; the crash flush lock: all need a console.
- `ps5_ps2_ftp.cpp` active-mode accept, `StoreFrom` on FTP when RNTO over a file is refused and the
  connection drops between steps, Content-Range totals and recursive JSON in the pack fetch: low.
- Round 2, left: the PS5HostSys code region's hole after `ps5_exec_free` (exit only); arcade images in
  the game list cache (re-scan fixes it); `markSoftNonExtended` after an overflowing soft result and the
  soft MADDA/MSUBA U flag (interpreter and recompiler agree); `CreateDisplaySurface` not asking which
  displays a plane supports (one plane on the console); the exported card's place chosen by index from
  the last list shown.

## Save states across PCSX2 versions, and the PGO report (2026-12-13)

- **Load Older Save States** (`[EmuCore] PS5ConvertOldStates`, on): states of version 9A59 to 9A5C (Crux2
  v1.0.8 to v1.0.25) are converted as they load instead of refused. The steps, each one upstream
  `[SAVEVERSION+]` change read from upstream's history: the pad type numbers moved up one when DualShock1
  came in (9A5A); the CD-ROM's new `TransferRemaining` took unused bytes and is worked out on every load
  anyway (9A5B); `VURegs::nextBlockCycles` s64 to s32 (9A5C); the FPU's 32 control registers to `fcr31`
  (9A5D). Upstream's other changes from 9A59 to cf68d51 were checked for what they save (SPU2's KeyOn/KeyOff
  renamed, same size and use); Crux2's own patches of v1.0.8 to v1.0.25 save nothing of their own (the VU
  `accflag` is left out on the PS5). On the console (build `9b9d88f2a7abca9a`): a v1.0.25
  state (9A5C: the FPU step) loaded and played in SLUS-20827 (a 5.8-minute session, closed cleanly), so the
  setting is on by default (the owner's decision of 2026-11-28). Each conversion is now written to the boot log
  (`save state: converting one of version ...`); the message went only to PCSX2's console before. Still to see:
  a state of v1.0.21 or before (9A59), which goes through all four steps (the pad, CD-ROM and VU ones untried).
- **`transferBytes` out of SIO2's part**: from v1.0.26 Crux2 saved it inside the SIO2 part, so upstream's states
  of the same version and Crux2's failed to load in each other (found by the save-layout audit of `ps5.patch`).
  It is now `PS5_sio2_transfer.bin`, an optional entry; a v1.0.26-or-later state (9A5D, "Unknown" as its build,
  no such entry) is still read with it inline. An untagged upstream build's 9A5D state is the one case read
  wrongly (it fails to load, at the next marker). To test: a state of v1.0.26 or later loads; a new state loads.
- **The audit's other findings**, no change needed: paraLLEl-GS states load only with paraLLEl-GS on (each side
  refuses the other's cleanly); the arcade entries are optional and ignored by upstream; a non-PS5 build of
  the patched tree would save the VU `accflag` (dead code today: the host tests do not compile it).
- **Pin moves**: `fetch-pcsx2.sh` warns when the pin's `g_SaveVersion` is not its `save_version=`, and
  `check-sources.sh` says whether PCSX2's master saves states as the pin does (both 9A5D today).
- **PGO**: `ps5/tools/pgo-staleness.py` and the build's report after a pin move ([`building.md`](building.md)).
  Today 2.06% of the profile's counts are discarded, 1.91% in `_cpuEventTest_Shared`; a new profile at the
  next console session brings it back to 0.

## More texture packs and GameHacking.org cheats (2026-12-14): cheats and MEGA/MediaFire packs work on a console

- **The PS2 texture pack catalog** (`[PS5] TextureCatalog`, on since the first console test listed no catalog packs with it off; `ps5_texture_catalog*.h/.cpp`): the
  catalog's repository as a ZIP from codeload.github.com, kept a week in `cache/texture-catalog.zip`, its
  `data/packs/*.yaml` read with libzip and rapidyaml. Of its 1037 packs (2026-12-14), 181 are offered, all
  downloadable on the console; 153 are the collection's (their creators are named on the collection's packs
  instead). `OfferFor` (on `Classify`) offers only a free file on the Internet Archive, MEGA, MediaFire or
  Google Drive (the owner's decision, 2026-12-15): withdrawn, withheld, serial-less, paid, password and
  link-only packs are left out. The Pixeldrain, Dropbox, GitHub and plain-address hosts were removed
  (2026-12-15): `HostOf` names only the four. The link-only rows in `bp_textures.cpp` stay, no longer reached.
- **Hosts** (`ps5_texture_catalog_logic.h`, resolved in `ps5_texture_catalog.cpp`): Google Drive
  (`drive.usercontent.google.com/download?...&confirm=t`), MEGA (the `g` API, then AES-128-CTR as the bytes
  come: `ps5_aes128.h`, checked against FIPS-197 and SP 800-38A), MediaFire (the page's download button), the
  Internet Archive (an item's largest archive). MEGA and
  MediaFire packs downloaded and unpacked on the console (2026-12-14, the owner's test of `e2050f9`); Google
  Drive and catalog Internet Archive items are untested from the console: a host
  that sends a page instead of the file makes the unpacking fail ("not an archive"); a big Google Drive file
  may need its own confirm token.
- **Archive codecs (2026-12-14)**: the console's libarchive is built with liblzma (the ports' XZ Utils 5.4.6),
  bzip2 and zstd (`build-deps.sh`, marker `libarchive-codecs`), after packs failed with "LZMA codec missing". 7z
  cannot be read as a stream (its index is at the end: libarchive's "Seek error", seen in
  `tests/texturepacks`): a 7z pack is spooled to `<textures>/.crux2-download.7z` and unpacked from there, so it
  needs twice its size free (the manager asks for 2.05x its size for a collection .7z; a catalog pack's size is known only when it starts). The PC test unpacks libarchive's
  7z LZMA/LZMA2/bzip2, .txz and .tbz samples as streams. To see on a console: a 7z pack from the catalog.
- **Which pack is installed** (2026-12-14, after the owner saw catalog packs shown as downloaded): the
  manager knew a game's folder, not which pack filled it, so every offer of a game with a folder read
  "installed already". A whole download now adds its name (`OfferedPack::file`: the collection's archive
  name or `catalog:<key>`) to `<serial>/replacements/crux2-packs.txt` (`PACKS_NOTE`); the manager says
  installed only for a pack named there. An empty `replacements` (PCSX2 makes one beside `dumps`) is no
  pack in the store or the library's badge. Untested on a console; packs from before carry no note.
- **The mipmap warning**: PCSX2's OSD message about compressed replacement textures without mipmaps is
  log-only on the PS5 (`ps5.patch`); the textures were used all along.
- **GameHacking.org** (`[PS5] GameHackingCheats`, on: on the console (build `e5693e983400b5b6`) six games' codes came, 10 to 49 cheats each, Cloudflare let it in; `ps5_gamehacking*.h/.cpp`): from a game's "Download
  cheats for this game" only. The PS2 list asked by title (`/system/ps2/<title>`, two spellings at most), the
  rows of the game's exact serial kept (two pages at most), the page's `codID[]` ids sent to
  `/inc/sub.exportCodes.php` (format PCSX2), three seconds between requests; saved as
  `SERIAL_CRC_gamehacking.pnach`; "nothing" remembered a week in `cache/gamehacking/`. The site was behind
  Cloudflare's block for this PC (HTTP 403), so the list's and pages' shapes are those other tools parse
  (tested with made-up pages, `tests/online/gamehacking_logic_test.cpp`). To see on a console: whether
  Cloudflare lets it in at all (the toast says so when not), and whether the list's rows carry the serial.

## Known problems

- paraLLEl-GS is slower than PCSX2's renderer in the heaviest game tested, and its picture is
  softer by design.
- The free BIOS (OpenPS2BIOS) is early work: many games reach their menus and go no further.
- RetroAchievements' hardcore mode is not offered; its sounds are not played.
- 50 Hz output does not exist on the console: PAL games alternate refreshes.

## Partial or not ported

- The reverted v1.0.19/v1.0.20 work of 2026-11-06 to 11-09 (not the published v1.0.19 and v1.0.20 of
  2026-11-15/16), checked against the code on 2026-12-12:
  - Done again in the releases: network shares in Settings > Folders (v1.0.19); the boot log kept in
    memory, Settings > Log, written when something goes wrong or on request (in place of Settings >
    Debug > Logs and the log writer thread); SMAA in the Anti-Aliasing row; the USB headset (the
    microphones row: the controller's microphone or a headset); the sandbox helper's retry
    (`elevation.cpp`) and, on 2026-12-12, its reference-count fix (above).
  - Not needed: the five-minute safety save in memory: auto-save is off by default ([PS5]
    AutoSaveMinutes) and saves only when set.
  - Left out: the profiler's sync-wait statistics (the owner, 2026-11-16, above); the study work's
    Expert switches, all off (measured EE cycles, aged-target write-back, constant-Z fills, auto-flush
    all, the shadow-volume counter, GPU palette from target, the +4 event test): gone with the revert,
    none shown to help on a console; target widening for a constant Z and LRPS2's native taps were
    never finished there. All in history (2bf2d08 and before).
  - CJK names: added again on 2026-12-12 (Noto Sans CJK JP 2.004, a subset made by
    `ps5/tools/make-cjk-font.py`, behind Roboto in the text and bold faces). To check on a console:
    a game with a Japanese name or description shows its letters, and the start takes no longer.
- The interface revamp: phases 1 to 4 are in (1: the inventory, the no-loss test,
  `settings-text.yaml`; 2: every setting's words, PCSX2's word for word where it has the setting and
  in its voice elsewhere; 3: the settings' home, the eight areas, the search and the performance
  overlay's sizes; 4: Home, the top bar of places, the library's filter row and strip, a game's page,
  the quick menu), and phase 5's polish. All of it is checked on the PC only (crawl, shots,
  inventory); nothing of it has run on a console (the items above say what to look at there). 60
  rows' area or section is a guess (`ps5/tools/settings-text.py doubtful`), for the owner. PCSX2's
  own descriptions keep the games they name (the owner's decision of 2026-11-15). The inventory does
  not see rows of states its fakes do not make (a typed cheat, saved controller profiles, backups on
  the drive, multitap ports, a share being changed).
- Porpoise ports in progress (networking, input/aim, texture-pack memory cap, steady 30,
  colour-blind filter, trophy pop-ups, launch arguments, recommended settings, backups,
  screenshots): see the Unreleased changelog as they land.

## Decisions on record

- PCSX2 stays a pinned revision plus `ps5.patch`; nothing goes upstream.
- Behaviour that cannot be checked without a console starts off by default.
- Release assets are the ZIP and `SHA256SUMS`.
- `PS5PX_PGO_SPLIT` stays off: measured worse on the console (2026-10-12).
- The RSQRT.S negative-zero change was not made: a console capture showed the existing behaviour
  was right.

## Found while integrating the Porpoise ports

- `ps5/tests/ps2ftp/run-ps2ftp-tests.sh` (not part of run-host-tests.sh; needs pyftpdlib) failed 4 of 13
  checks on the PC when the networking changes came in. Run again on 2026-12-12 (pyftpdlib 2.x): 15
  checks, 0 failed, in passive and active-only mode.
- Before the Light gun choice, nothing in the interface plugged a GunCon 2 in, and
  `PS5InputSource::SetGunCon2Defaults` had no caller: the light gun worked only through a hand-edited
  ini. The choice now does both; check on the console that a light-gun game sees the gun.
- The ugen code (raw USB) comes from Porpoise's open pull requests (pr36, pr37), not its main branch;
  the notices entry names main's revision.
- The recomp kit's three runner files (PS5_Crux2Recomp's `ps5/runner/`, on its `main` since
  2026-11-15) come from kit v1.6.4, older than the
  runner and Vendetta patches in `crux2recomp/ps5/patches/ps2recomp/` (rebased for PS2Recomp d21b8ac).
  The kit is made and its tools start, but no module has been made with it since: check one game on
  Windows and Linux before a release ships it.
- **Mesa is held at `0618bfe0ffb`** (`ps5/patches/mesa-27/HOLD`, the owner's decision of 2026-11-15).
  The refresh to Mesa main `aead7293cfd` (commit 9ad6b51; its 0012 is 38 MB with deleted binaries'
  old contents stripped, `ps5/tools/strip-binary-delete-preimage.py`) hung the GPU on each game's
  first start with a cold shader cache (`radv/ps5: the GPU has not reached submission ...`); the same
  build with this merge played fine. Before refreshing again, bisect 0618bfe0ffb..aead7293cfd (ACO's
  scheduler rework and RADV's push-constant/descriptor rework are the first suspects; the four
  hand-merged files are listed in 9ad6b51's message) and test a game's first start on the console.
  `check-sources.sh` reports Mesa as held while 0012 is the HOLD revision.
- HD texture packs download in 4 MiB pieces over 10 connections by default (a fresh connection per
  piece, slow pieces restarted): untested on the console. Whether the Internet Archive throttles per
  connection or per address shows in the boot log's `texture packs:` lines every 5 s; up to N+3
  pieces (52 MiB at 10) are held in memory. `Download connections` = 1 is the old single stream.
- CI runs the download's end-to-end test since 2026-12-12 (`libcurl4-openssl-dev libarchive-dev` added to
  its apt line; 36 checks pass on the PC).
- `ps5/tests/bigpicture/run-bigpicture-tests.sh <dir> shots` passes again (2026-12-12; it had come down
  to 3 failed checks, all the preview's): the disc's More menu has four rows now and the script still
  went down to a seventh; and the made-up download moved on only while a screen drew its bar, which
  the texture pack manager does not (it shows a row), so its two downloads never ended. The download
  goes on each frame now, as the console's does on its own thread.

