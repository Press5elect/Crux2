# Crux2

<p align="center">
  <img width="1920" height="1080" alt="Crux2 — PlayStation 2 emulation on PS5" src="https://github.com/user-attachments/assets/803a5dc9-c0b7-4750-9186-3b02078ad337" />
</p>

<p align="center">
  <strong>PlayStation 2 emulation, built for PlayStation 5.</strong><br />
  A native PS5 homebrew port of <a href="https://github.com/PCSX2/pcsx2">PCSX2</a>, with a controller-first interface, Vulkan graphics and storage options designed around the console.
</p>

<p align="center">
  <a href="https://github.com/Press5elect/Crux2/blob/main/CHANGELOG.md">Changelog</a> ·
  <a href="https://github.com/Press5elect/Crux2/tree/main/docs">Documentation</a> ·
  <a href="https://github.com/Press5elect/Crux2/issues">Issues</a> ·
  <a href="https://github.com/Press5elect/Crux2/blob/main/LICENSE">License</a>
</p>

---

Crux2 runs as the native PS5 homebrew title **`PPSA99249`**. It uses PCSX2's x86-64 recompilers, a PS5 host and a Big Picture-style interface made for a television and DualSense. Its graphics stack is Vulkan with Mesa RADV linked into the title.

Games can be launched from the title's own folder, the console's internal or M.2 storage, USB drives, SMB and NFS network shares, the console's disc drive, or a USB DVD drive. Crux2 does **not** need a HEN payload.

> [!IMPORTANT]
> **This is an unofficial port.** Crux2 is not a PCSX2 build and is not supported by the PCSX2 project. Do not report Crux2 issues to PCSX2.
>
> **Test status matters.** The maintainer reports testing development builds on one PS5. That does not mean every game, setting or newly added feature has been tested on hardware. Features called out as experimental or not yet tested below should be treated accordingly.

> [!WARNING]
> **Use your own material.** Crux2 does not include or provide commercial games, PlayStation 2 BIOS files, arcade BIOS files, dongles, firmware or encryption keys. Use only material dumped from hardware and games you own. See [`NOTICE`](NOTICE), [`LICENSE`](LICENSE) and the legal notices shipped with the title.

## At a glance

| | |
|---|---|
| **Platform** | Jailbroken PlayStation 5 |
| **Title ID** | `PPSA99249` |
| **Emulator core** | PCSX2, with Crux2's PS5 port layer |
| **Graphics** | Vulkan / Mesa RADV; PCSX2 hardware renderer and paraLLEl-GS option |
| **Controls** | DualSense; DualShock 4; additional input paths are listed below |
| **Game sources** | Internal storage, M.2, USB, SMB, NFS, console disc drive and USB DVD |
| **Latest documented version** | `v1.0.32` — 31 December 2026 |
| **License** | GPL-3.0-or-later with an additional attribution term; see [`NOTICE`](NOTICE) |

## Highlights

### Native PS5 experience

- Starts directly into a television-friendly game library instead of a desktop interface.
- Designed around DualSense navigation, with a quick menu, game pages and per-game settings.
- Multiple library layouts, filters, favourites, collections, quick views, game artwork and metadata.
- Customisable skins, accent colours, backgrounds, startup animations and menu music.
- A screen-care mode intended to reduce static elements on OLED displays.

### PS2 emulation and graphics

- PCSX2's x86-64 recompilers and emulation settings, adapted to the PS5 host, with Crux2's own additions such as **Wait Loop Detection With Shifts** (on by default).
- Vulkan rendering through a RADV driver built for the console.
- Internal resolution scaling, blending accuracy options, Rasterizer Ordered View and GPU/CPU performance statistics.
- **Automatic GPU Tuning** (on by default): less graphics work for the same picture in games with many blended layers. In SLUS-21376 at 6x, one console measured 11.1 ms of GPU time a frame instead of 16.7 ms.
- **Complete Frames Without Deinterlacing** (on by default, with Automatic deinterlacing): games that draw whole frames but send them interlaced are shown as drawn, without deinterlacing shimmer.
- FSR 1, NVIDIA Image Scaling (NIS), CAS sharpening, FXAA, SMAA and SSAA options.
- Optional 120 Hz output and frame-generation methods. HDR10 and VRR availability depends on the display and the feature's test status.
- paraLLEl-GS is available as an alternative graphics renderer; it is not necessarily faster than the default hardware renderer.

### Game library and storage

- Disc images: `.iso`, `.chd`, `.cso`, `.zso`, `.gz`, `.bin`, `.mdf`, `.nrg` and `.img`.
- Game folders can be added from internal storage, M.2, USB or network shares.
- SMB 2/3 and NFS network game folders.
- PlayStation 2 DVDs from the console's drive, plus CDs and DVDs from a compatible USB DVD drive.
- Built-in disc imaging to supported image formats and destinations.

### More than standard PS2 games

- **Namco System 246, System 256 and Super System 256** arcade support, based on PCSX2x6. A System 256 DVD title has been tested by the maintainer; other arcade media and game types have not all been tested.
- **RetroAchievements**, cheats, patches and game-specific fixes.
- Texture packs, downloaded on the console from the Internet Archive collection and, with **More texture packs** (on by default), from the PS2 texture pack catalog's packs on the Internet Archive, MEGA, MediaFire and Google Drive, and Crux2's **Runtime Texture Enhancement (RTE)** texture-upscaling path. Some of the newer filters remain untested in Crux2 on a console and are disabled by default.
- Memory-card management, save-state management, automatic backups and memory-card synchronisation.
- PS2 network adapter and hard-drive support.

## Requirements

- A **jailbroken PS5 with kstuff**.
- **ShadowMountPlus**, or another launcher able to run homebrew titles from `/data/homebrew/`.
- A PlayStation 2 BIOS dumped from your own PS2.
- A DualSense controller. A DualShock 4 can also be used.
- For USB drives: a payload loader (`elfldr`) listening on **port 9021**, as provided by the relevant kstuff setup.
- Firmware: Crux2's helpers for USB drives, `/data`, fast writes and notifications know firmware **1.00 to 14.42**. A user runs v1.0.30 on firmware 14.42; the helpers have not been confirmed there yet.

The USB-drive helper is not required for games stored in the title folder, internal storage, M.2 storage or network shares. If the payload loader is unavailable, Crux2 can still start; USB-drive access will simply be unavailable.

## Installation

1. Download the Crux2 PS5 package from the project's distribution page or the relevant published build.
2. Transfer the **`PPSA99249`** folder to:

   ```text
   /data/homebrew/PPSA99249/
   ```

3. Put your own PS2 BIOS file in the package's `bios/` folder.
4. Put games in `games/`, add another game folder in Settings, connect a supported USB drive, or configure a network share.
5. Start **Crux2** from your homebrew launcher.

The package files need to remain readable, writable and executable by the console. The distributed package sets them to mode `777`; use an FTP client that preserves those permissions when transferring the files.

### Updating

The built-in updater is the simplest route:

**Settings → Network → Updates → Check for Updates**

Crux2 downloads the update from GitHub, checks it and replaces the files belonging to the application. User data such as settings, BIOS files, memory cards and save states is kept separately from the files shipped by a build.

You can also transfer a newer `PPSA99249` folder over the existing one. Keep a backup of your data before replacing files manually.

## Where to put games

Crux2 scans for games at startup and after a game closes. In the library, press **Square** to scan again, or use **Settings → Games and saves → Game List → Scan For New Games**.

| Location | How Crux2 finds games |
|---|---|
| Title folder | Put games in `games/` or any subfolder below it. |
| Internal storage | Add a folder in Settings, or use recognised folders such as `Crux2`, `PS2`, `ps2iso` or `playstation2` at the storage root. |
| M.2 storage | Add a folder in Settings, or use the recognised folder names at the root of the M.2 volume. |
| USB drive | Use a recognised PS2 folder at the drive root, or add a folder in Settings. USB access requires the payload loader on port 9021. |
| Network share | Configure SMB or NFS in `network.cfg`, then restart Crux2. |
| Optical disc | Insert a supported PS2 disc in the console's drive or a compatible USB DVD drive. |

Only recognised folders or folders explicitly added in Settings are scanned; Crux2 does not scan every folder on an entire USB drive by default.

### Network shares

Crux2 creates a `network.cfg` template in its title folder on first start. A basic SMB entry looks like this:

```ini
# path = 192.168.1.10/Games/PS2
user = guest
password =
```

- Replace the example with the server's **IP address** and share path. Do not rely on the console resolving a local network name.
- Remove the leading `#` and add one `path` line for each game folder.
- For a guest share, keep `user = guest` and leave the password empty. Otherwise, enter the account used by the NAS or PC.
- SMB 2 and SMB 3 are supported; SMB 1 is not.
- Restart Crux2 after changing `network.cfg`.

Network games are read while they run, so a stable wired connection is recommended. **Enable CDVD Precaching** loads the disc image into memory before the game starts; this increases initial loading time but avoids depending on the share during gameplay. Memory cards, settings and save states remain on the console, not on the game share.

### Optical discs

- The console's own drive reads PlayStation 2 DVDs, but not PS2 CDs.
- A compatible USB DVD drive can read PS2 DVDs and CDs. Connect it before or while Crux2 is running.
- Disc-drive support is experimental and hardware-dependent. The maintainer has tested it on one console.
- Crux2 can create an image from a disc in a supported drive. The resulting image can be saved to console storage, a USB drive or a network share.

## The interface and controls

The interface is designed for a TV and controller. The top-level tabs are **Home**, **Library** and, when a disc is present, **Disc**. **Options** opens Settings from the main screens; in a game it opens the quick menu.

The library includes ten views: Shelves, Grid, List, Flow, Bookcase, Table, Showcase, Wheel, Wall and Discs. It also supports search, sorting, filters, favourites, collections and quick views. A game's page brings together its overview, save states, individual settings, patches/cheats and texture packs.

### Default DualSense mapping

| PlayStation 2 input | DualSense |
|---|---|
| D-pad, sticks, Cross, Circle, Square, Triangle, L1/R1, L2/R2, L3/R3 | Same control |
| Select | Click the left half of the touch pad |
| Start | Click the right half of the touch pad |
| Quick menu | Options |

The PS and Create buttons are handled by the console and are not passed to the title. Every game button can be remapped in **Settings → Controls → Controllers**; quick-menu hotkeys are configured separately.

Other input features include multiple signed-in controllers, multitap layouts, DualSense motion aiming for GunCon 2 games, USB keyboards and USB microphones for supported karaoke games. PlayStation Move aiming requires the Move Management payload. Additional USB gamepads (including Xbox 360 devices) are experimental; a DualShock 3 on its cable has worked on a console, the others have not been tried there. USB guitars (PS3, Xbox 360, PS4 and PS5 ones, CRKD guitars included) are read the same way: turn on **Settings → Controllers → USB controllers (experimental)**, start a game and strum once, and the guitar takes port 1 as a PS2 guitar until you unplug it or close the game.

PS3 controllers (DualShock 3 and SIXAXIS) can also be used wirelessly through a USB Bluetooth adapter; the console's own Bluetooth cannot be used for them. This is experimental: one controller and one adapter (RTL8761B) have worked on a console. The controller's PS button opens the quick menu in a game.

1. Plug the adapter into the console and turn on **Settings → Controls → PS3 Controllers via Bluetooth**.
2. Choose **Pair a PS3 Controller** and connect the controller with a USB cable. A message says when it is paired.
3. Unplug the cable and press the PS button.
4. Map it under the controller port with **Map to USB Controller**.

Common adapters with a CSR8510 chip need nothing else. Adapters with a Realtek RTL8761B or RTL8761C chip need their firmware, which Crux2 downloads once. Intel and MediaTek adapters are not supported. To use the controller with a PlayStation 3 again, connect it to that console with the cable.

Crux2 also offers a remote-control page for a phone or computer under **Settings → Network → Remote Control**. Open the QR code shown by Crux2 to connect.

## Graphics, image quality and performance

Crux2 uses PCSX2's graphics settings adapted to the PS5 Vulkan/RADV stack. The default internal resolution is **6x**; the best setting depends on the game and whether the limit is the emulated CPU, the graphics thread or the GPU.

| Feature | What it does | Notes |
|---|---|---|
| Vulkan / RADV | Main hardware graphics path | RADV is linked into the title and built for the PS5 environment. |
| paraLLEl-GS | Alternative GS renderer using compute shaders | Can be slower in demanding games and has a different image character. |
| FSR 1 | Upscales a lower internal resolution | Useful when a game cannot sustain a higher native internal resolution. |
| NIS / CAS | Upscaling and sharpening options | Configure in Picture → Graphics. |
| FXAA / SMAA / SSAA | Anti-aliasing choices | Some of the newer AA paths are not yet verified on a console. SSAA is intended for an internal image larger than the output. |
| 120 Hz output | Requests a 119.88 Hz display mode where supported | The maintainer has tested 119.88 Hz on one display. The console/display may fall back to 59.94 Hz. |
| VRR | Variable refresh output | Experimental; not verified on a VRR television in the published guide. |
| HDR10 | Outputs HDR10 when supported | Requires HDR enabled on the console and an HDR display; not verified on a console in the published guide. |
| Frame generation | Inserts generated frames between game frames | Crux2's own method, AMD FSR 3 optical flow or MihawkGen; not AMD FSR 3/4's game-integrated frame generation. |

### Texture upscaling (RTE)

Crux2 integrates **RTE (Runtime Texture Enhancement)**, the texture-upscaling engine also used by OGBox. It can redraw stable game textures at larger sizes and use the enhanced result in place of the original texture.

The available paths include Edge-Keeping, FSR 1-based filtering, FSRCNN and Real-ESRGAN. **Texture Upscaling is off by default pending console validation.** The newer FSRCNN and Real-ESRGAN integrations are specifically not confirmed as tested in Crux2 on a PS5; OGBox's use of the same engine does not itself prove that every Crux2 integration works correctly.

### Understanding performance

Turn on **Show FPS**, **Show Speed Percentages**, **Show CPU Usage** and **Show GPU Usage** in the on-screen display to see what limits a game:

- **Emulation speed is 100%, but the game's FPS is low:** the game itself may be running at its original PS2 frame rate. A 60 FPS patch can also demand more from the emulated CPU.
- **Speed is below 100% and EE usage is high:** the emulated CPU is the likely limit. Test Multithreaded VU1 where appropriate, and avoid an unnecessarily high EE Cycle Rate.
- **Speed is below 100% and GS usage is high:** the graphics thread may be the limit. GS Thread Split and Threaded Graphics Driver can help in some games.
- **Speed is below 100% and GPU usage is high:** reduce the internal resolution or use an upscaling option.

Shader compilation can cause stutter the first time an effect appears. Compiled shaders are cached for later runs. Until a new effect's own shader is ready, a general one draws it (Ubershaders, on by default).

## Arcade support

Crux2 supports arcade titles designed for **Namco System 246, System 256 and Super System 256**, using code from PCSX2x6. Arcade support is separate from ordinary PS2 game launching and does not include arcade BIOS files, game media, boot programs or dongles.

You must supply the relevant material dumped from hardware you own. System 256 titles require a System 256-compatible COH-H BIOS; a System 246 BIOS does not provide the required memory map. A System 256 DVD title (NM00026) has been run on a console by the maintainer. CD, hard-disk, light-gun and driving titles have not all been tested.

The arcade setup is more involved than adding a PS2 ISO. Follow the dedicated [Arcade games section in the user guide](https://github.com/Press5elect/Crux2/blob/main/README.md#arcade-games-namco-system-246-and-256-new) and the PCSX2x6 documentation before configuring it.

## Saves, memory cards and achievements

- **Save states:** create, load, undo the last load and resume a game from its latest state. The latest documented build adds conversion for older PCSX2 save-state formats from Crux2 `v1.0.8` through `v1.0.25`.
- **Memory cards:** Crux2 creates standard 8 MB cards and can keep a separate card for each game. A memory-card manager can import supported save files, copy saves between cards and export saves as `.psu`.
- **Backups:** back up memory cards and save states to a USB drive or a writable network share. Automatic memory-card backups are also available.
- **RetroAchievements:** sign in with your RetroAchievements account to see achievements and leaderboards. Hardcore mode and achievement sounds are not supported in this build.
- **Cheats and patches:** use PCSX2-compatible `.pnach` files, download supported collections, or enter raw cheat lines in the interface. A game's *Download cheats for this game* also fetches that game's codes from GameHacking.org (**Cheats from GameHacking.org**, on by default), one game at a time. *Delete cheats* on a game's Cheats page takes out one cheat or deletes a whole cheat file. Cheats and patches must be enabled for the game.

Back up important cards and states before experimenting with cheats, patches, per-game settings or older save formats.

## Data folders

By default, files live in the title folder:

```text
/data/homebrew/PPSA99249/
```

Common folders and files:

| Path | Contents |
|---|---|
| `bios/` | Your PS2 BIOS (and arcade board BIOS, where applicable) |
| `games/` | Game images and folders |
| `memcards/` | Memory-card images |
| `sstates/` | Save states |
| `inis/PCSX2.ini` | Emulator settings |
| `gamesettings/` | Per-game settings |
| `covers/`, `pictures/` | Game covers, title screens and gameplay pictures |
| `cheats/`, `patches/` | Cheat and patch files |
| `textures/` | Texture replacement packs |
| `snaps/` | Screenshots and GS dumps |
| `cache/`, `radv-shader-cache/` | Game-list and graphics shader caches |
| `network.cfg` | Network-share configuration |
| `crux2-boot.log` | Startup information, warnings, errors and crash report |
| `logs/emulog.txt` | PCSX2 emulator log |

### Keeping data outside the application folder

If `/data/crux2/` exists and is writable when Crux2 starts, the title uses it for supported user data such as `inis/`, `memcards/`, `sstates/`, `bios/`, `covers/`, `pictures/`, `cheats/`, `patches/`, `gamesettings/`, `textures/`, `snaps/`, `cache/`, `logs/`, `saves/` and `card-undo/`.

Nothing is migrated automatically. Create `/data/crux2/` over FTP and copy the data you want to preserve (at minimum your BIOS, settings, memory cards and save states). The `games/` folder in `/data/crux2/` is also scanned. **Settings → System → About → Data Directory** shows which data folder is active.

## Current development status

The latest documented changelog entry is **v1.0.32 (31 December 2026)**. It adds ubershaders (on by default), which draw a new effect at once instead of waiting for its shader, lets the optimised shaders always replace the quickly built ones, and makes the CRKD Les Paul, Xbox edition, work. Ubershaders and that guitar have been confirmed on a console. Before it, v1.0.31 fixed scrambled textures in games that send textures while they draw, took load off the processor and the GPU in some games, and added PS3 controllers through a USB Bluetooth adapter (off by default, experimental). The texture fix and PS3 controllers have been confirmed on a console. v1.0.30 fixed the graphics driver's waits for the GPU (flickering, broken pictures or a crash could follow, very rarely), handed work to the GPU from a thread of its own, and let Crux2's helpers start on firmware 14.20 to 14.42 (a user runs it on 14.42). v1.0.29 added Automatic GPU Tuning (on by default) and USB guitar controllers (off by default, experimental), on PCSX2 master of 23 December 2026. RTE-based texture upscaling options from v1.0.27 remain disabled by default until confirmed on console.

The maintainer reports a six-minute test in a demanding game at 6x internal resolution, full blending accuracy and Rasterizer Ordered View: 100% emulation speed apart from four short dips, averaging 59.2 frames per second. This is one test on one console, not a compatibility or performance guarantee for every game.

See the [full changelog](https://github.com/Press5elect/Crux2/blob/main/CHANGELOG.md) for version-by-version changes and the [release notes index](https://github.com/Press5elect/Crux2/tree/main/docs/releases) for longer notes.

## Known limitations and experimental features

Crux2 is actively developed, and not every PCSX2 setting or PS5-specific feature has been verified on hardware. Among the limitations documented by the project:

- Compatibility and performance vary by game; a game that is full speed can still run at its original PS2 frame rate.
- HDR10, SMAA and some newer graphics paths have not been fully validated on a console.
- VRR is experimental and has not been tested on a VRR display in the published guide.
- USB gamepads beyond the console's standard controllers are experimental.
- Some arcade media types and arcade game genres have not been tested.
- RetroAchievements Hardcore mode and achievement sounds are not available.
- There is no video capture support, no USB wheel/camera passthrough to games and no 50 Hz system output mode.
- The interface is English-only.
- The bundled early OpenPS2BIOS implementation is not a replacement for a BIOS dumped from your own PS2; compatibility is limited.
- paraLLEl-GS may be slower than PCSX2's main renderer in demanding games.

A feature being present in Settings does not mean every combination has been tested on a PS5. Treat options marked experimental or new in the changelog as such.

## Troubleshooting and bug reports

Start with the boot log. In Crux2, open **Settings → System → Log** to inspect the current run, the previous run and PCSX2's emulator log. **Copy the logs to…** saves them to a USB drive or network share. If a run did not crash, choose **Save the log** before leaving the game.

The main files are:

- `crux2-boot.log` — the current run's startup path, warnings, errors and crash report.
- `crux2-boot.previous.log` — the previous run's boot log.
- `logs/emulog.txt` — PCSX2's own log.

When reporting a problem, include the Crux2 version, PS5 firmware environment, game ID/region, storage source, relevant graphics/emulation settings, steps to reproduce and the logs. For a performance issue, include the on-screen performance figures and, when requested, a profile/test-run log.

**Do not upload BIOS files, game images, arcade media, dongles, account credentials or `network.cfg`.** Remove personal network details before sharing logs or configuration files.

Open a Crux2 issue here: <https://github.com/Press5elect/Crux2/issues>.

## Developer documentation

The root README is also copied into the packaged title as the user guide. Build and development material is indexed separately:

- [Documentation index](https://github.com/Press5elect/Crux2/blob/main/docs/README.md)
- [Development workflow](https://github.com/Press5elect/Crux2/blob/main/docs/dev/workflow.md)
- [Building Crux2](https://github.com/Press5elect/Crux2/blob/main/docs/dev/building.md)
- [Architecture and source tree](https://github.com/Press5elect/Crux2/blob/main/docs/dev/architecture.md)
- [Patching and upstream components](https://github.com/Press5elect/Crux2/blob/main/docs/dev/patches.md)
- [Testing](https://github.com/Press5elect/Crux2/blob/main/docs/dev/testing.md)
- [Debugging and logs](https://github.com/Press5elect/Crux2/blob/main/docs/dev/debugging.md)
- [Known open work and untested features](https://github.com/Press5elect/Crux2/blob/main/docs/dev/open-work.md)
- [Release process](https://github.com/Press5elect/Crux2/blob/main/docs/dev/releasing.md)
- [Native code modules (experimental)](https://github.com/Press5elect/Crux2/blob/main/docs/native-modules.md)

## Credits and license

Crux2 is based on PCSX2 and uses components from the PS5 homebrew and Vulkan/Mesa ecosystems, as well as other third-party libraries and assets. Their authors, revisions and licences are recorded in the repository's component notices and in the `licenses/` folder shipped with the title.

**Crux2 by Press5elect.** Copyright © 2026 Press5elect. The project is licensed under **GPL-3.0-or-later**, with an additional attribution term permitted by section 7(b): anyone who conveys Crux2 code, or a work based on it, in whole or in part, must retain the credit **“Crux2 by Press5elect”** in source-file copyright notices and in the work's legal notices and About page. This applies whether the work was made by a person, with an AI system or with another automated tool. The complete term is in [`NOTICE`](NOTICE).

Running Crux2 or modifying it for private use does not trigger the redistribution condition. Redistribution must follow the full licence and `NOTICE`. See [`LICENSE`](LICENSE), [`NOTICE`](NOTICE), [`ps5/ASSETS.md`](https://github.com/Press5elect/Crux2/blob/main/ps5/ASSETS.md) and the `licenses/` directory for the full notices.

PlayStation, PS2, PS5 and DualSense are trademarks of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Sony Interactive Entertainment or the PCSX2 project. Vulkan is a registered trademark of the Khronos Group; the RADV driver in this build is not a conformant product.
