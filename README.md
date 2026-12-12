<p align="center"><img src="assets/logo/vboycolor-logo.png" alt="Original VBoy Color logo" width="300"></p>

<h1 align="center">VBoyColorQOL</h1>
<p align="center"><strong>v1.0.0-beta.12.5</strong> · Windows x64 / PC VR</p>

VBoyColorQOL is an independent quality-of-life fork of [VBoy Color by yuk27](https://github.com/yuk27/VBoyColor). It focuses on visual accessibility, library organization, original Virtual Boy controller support and safer storage on Windows desktop and PC VR, rather than changing the emulation core or promising higher performance. It retains VBoy Color's Beetle VB emulation core, stereoscopic rendering, color modes and color packs.

This is the first public beta of VBoyColorQOL, version `v1.0.0-beta.12.5`. It is not an official upstream release. No ROMs are included. Nintendo, Meta and Bliss-Box are not affiliated with this project.

## Download and setup

Get the Windows x64 ZIP from [this fork's releases](https://github.com/Anonymous456854/VBoyColorQOL/releases). Development artifacts are available through [GitHub Actions](https://github.com/Anonymous456854/VBoyColorQOL/actions). The executable filenames remain `VBoyColor.exe` and `VBoyColorVR.exe` for compatibility with existing installations and the emergency recovery script. The apps retain the original VBoy Color logo, window titles and in-app branding; VBoyColorQOL is the name of this independent fork and release package.

1. Extract the entire ZIP into a writable folder. Do not run the program from inside the archive.
2. Put your legally obtained `.vb` ROMs in `roms/`. Keep the supplied `colorpacks/` folder.
3. Run `VBoyColor.exe` for desktop, or `VBoyColorVR.exe` for PC VR with a configured OpenXR runtime and connected headset.
4. Standard controller mode is the default for fresh settings. For an original Virtual Boy controller connected through a Bliss-Box Gamer-Pro Advanced.2 (GPA) USB adapter, enable Settings → Controls → Virtual Boy controller mode. Read and accept the first-use warning.

The distribution target is Windows x64, including Meta Quest connected to a Windows PC for VR. Native Quest APKs, Android, Linux and standalone Libretro builds are not part of this fork's supported release. See the original project for its other platforms.

## What's different from upstream

- Original Virtual Boy controller support through the GPA adapter: both D-pads, A/B, L/R, Start/Select, raw joystick axes and hats, corrected physical A/B ordering and menu shortcuts.
- Reversible Virtual Boy controller mode, with a first-use hardware warning and standard controller defaults. Each mode has independent saved gameplay mappings and desktop hotkeys; switching restores that mode’s settings.
- Mode-dependent VR controller/laser toggle, offline emergency recovery, and less intrusive laser movement when navigating with buttons or sticks.
- Start + Select menu chord consumes both buttons until release; a Select-only release opens Game details without conflicting with the chord.
- Four-column square-card library, compact six-row full-width List view, game details, typed 0–100 scores, categories, favorites, a direct sort picker, controller-accessible search and a separate ten-game Recents page. Sorting preserves the current screen position; returning from Game details follows the edited ROM.
- Manual artwork takes priority over optional downloads. Generated title-screen artwork uses a dark matte with aspect-correct pixel scaling.
- ROM-content-based score, category and favorite metadata. Renaming the ROM does not change its identity if the bytes are unchanged.
- Organized battery-save storage, non-overwriting legacy SRAM migration, safer individual file replacement, SRAM retry and error recovery, and protected folder copying.
- Compact menu-only successful save-state confirmation; successful state loading resumes without an overlay. Save and load failures still report errors.
- Reduced redundant Library work, reusable icon/thumbnail resources and improved stale-result handling.
- Configurable local clock (12/24-hour time, Small/Medium/Large), clearer controller button hints, compact color-coded score/category/favorite badges and aligned three-dot color-pack indicators. Close game is directly below Resume, Support is under Settings, and the About page and upstream update checks are removed.
- Eighteen bundled color packs, including Virtual Color Breakout, with base-game filenames and case-insensitive title matching in addition to ROM CRC/size matching.

## Controllers and menu navigation

The existing keyboard, ordinary gamepad and Quest controller profiles remain available in standard mode. The GPA-specific mode is intended only for an actual Virtual Boy controller through the tested adapter; other adapters have not been verified. Do not enable it for ordinary controllers.

| Action | Virtual Boy mode (GPA) | Standard mode |
|---|---|---|
| Open menu from game | Select + Start together | Menu / Guide, Select + Start on compatible gamepads, or PC keyboard menu key |
| Navigate | D-pad | D-pad or stick |
| Choose / back | A / B | A / B |
| List / Card view | R | Y |
| Sort and search picker | L | X |
| Game details | Select (release by itself) | Left stick click (L3) |

The Windows desktop menu can also be operated with a mouse and keyboard (arrow keys, Enter, Esc; Tab or Esc opens the menu with default bindings). Mouse right-click or a long press on a game can open its details. Hotkeys and remapping are in Settings → Controls. Per-game controller overrides are also mode-specific; screen/color preferences are unchanged. On upgrade from the previous shared controller settings, legacy custom button mappings remain in VB mode, standard starts with its previous actual defaults, and existing desktop hotkeys are copied into both profiles as a starting point. Each mode's reset and per-game overrides are independent. Desktop and PC VR settings files remain separate; the expanded settings format is migrated automatically. Back up old settings before upgrading, especially if you may downgrade.

In PC VR, the left Quest Menu button may be reserved by your runtime; the existing long left-stick-click menu shortcut is available. A short L3 press in Library opens Game details. Select/Edit triggers on a Select-only release. The Select + Start menu chord consumes both buttons until both are released.

### VR controller toggle and emergency recovery

Settings → Controls has one mode-dependent toggle:

- **VR hand controllers** in VB mode: OFF disables Quest pointer, button and stick input without disabling the physical GPA controller.
- **VR laser pointer** in standard mode: OFF disables the laser only; Quest buttons and joysticks remain available.

If you lose menu access, close `VBoyColorVR.exe`, then run **Enable Quest Controllers (Emergency).cmd** beside it and relaunch. It does not need the headset connected. It enables Quest hand controllers/pointer in `settings-vr.dat` without intentionally resetting controller bindings, controller mode or other preferences. An unreadable settings file is not silently reset.

## Library

Use the top chips to choose all games or games with color packs, change sorting, and switch List/Card view. Use L (VB mode) or X (standard mode) to open the organization picker. A confirms and B cancels. The picker contains A–Z, Official, Unreleased, Homebrew, and High to low score. Category sorts prioritize that category rather than hiding other categories. Favorites lead A–Z and the selected category only; they do not override score or recent-play order. Unrated games sort last by score. Changing the sort keeps the current screen/index position. On startup the Library stays at the top of the chosen sort while background metadata arrives, rather than scrolling to the first alphabetical ROM.

Search is available via the magnifying-glass header button or **Search games...** in the L/X picker. Type with the existing on-screen keyboard or PC keyboard and choose Done (Enter on PC). The search matches substrings of ROM filename stems without ASCII case sensitivity, combines with the color-pack filter and current sort, and works in both views. The active icon is amber and the header shows the match count. B cancels without applying edits; an empty result is shown explicitly. **Clear search** or an empty search restores the list. Search is session-local and does not affect Recents.

Open Game details by releasing Select in VB mode, clicking L3 in standard mode, or using the pointer's Edit action to set a category (Official, Unreleased, Homebrew or none), score (whole numbers 0–100, blank or Clear score for unrated), and Favorite Game. A small amber star marks a favorite. Official, Unreleased and Homebrew badges are gray, orange and red respectively, and score badges range from red through yellow to green. Recognized games receive default categories; you can override or clear them. Scores and favorites are always user annotations, not supplied by the emulator.

Recents shows up to ten most recently played games available in the library. It shares the view preference with Library but not its search, category ordering or color-pack filter.

### Artwork

Put matching PNG or JPEG images in `roms/BoxArt/`, with the same filename stem as the ROM. Square images fit best. For example, `Bound High.vb` and `BoxArt/Bound High.png`. Manual artwork always wins. Settings → Library → Download box art controls optional cover downloads from the Libretro thumbnail collection. Exact catalogue names take priority; known base titles also match across capitalization, punctuation and trailing region, revision or translation tags. Where multiple regional covers exist, the matching region is preferred when possible. Unknown names retain the exact-name lookup, and missing covers fall back to a generated title-screen image. Manual covers still require the exact ROM filename stem. Some games have very small logos, menus or other imperfect captures; supply a manual cover if desired. Make thumbnails again rebuilds generated fallbacks, not manual images.

See `roms/BoxArt/README.txt` in the Windows ZIP (the [source instructions](assets/BoxArt-README.txt) are also in this repository).

## Clock

Settings → Clock (above Support) lets you choose 24-hour or 12-hour local time and Small, Medium or Large text. The defaults are 24-hour and Small (the original upstream clock style); Large retains the fork's larger clock. Choices autosave separately for desktop and PC VR, and apply in both controller modes. Existing settings migrate automatically to the new format with the new clock defaults.

## Colors and VR

The original Auto (layer/depth coloring), Multicolor, Gradient and Tint modes remain. The eighteen built-in packs, including Virtual Color Breakout, are used in Auto/Multicolor where available. Bundled pack filenames use base game titles, without region or revision suffixes. The resolver first honors an exact custom `.vbcp` beside the ROM, then checks recorded CRC/size matches (including aliases) and normalized base titles. Matching ignores ASCII case, punctuation and trailing parenthesized/bracketed region, revision or translation tags; alternate Innsmouth titles are recognized. Library detection and gameplay share the same resolver. A title match is a fallback, not a guarantee of full tile compatibility across different ROM revisions. See [color-pack documentation](docs/COLOR_PACKS.md).

The original screen placement, LED/Sharp/Smooth looks, VR passthrough and 3D screen/IPD offset settings remain. With 3D screen on, each eye receives its own image; off displays the left view to both eyes. Flat desktop also retains the existing 3D output options. Save states, screenshots, hotkeys, RetroAchievements, and upstream's recording/TAS and painting tools remain available where originally supported. Successful state saves show a brief small confirmation only while the menu is open. Successful loads resume silently; errors remain visible. These retained features have not all received separate exhaustive regression tests.

## Files, saves and portability

With default Windows folder settings:

```text
VBoyColor.exe
VBoyColorVR.exe
Enable Quest Controllers (Emergency).cmd
colorpacks/
roms/
  Game.vb
  BoxArt/
    Game.png
    metadata.tsv
  Saves/
    Game.srm
  States/
    settings.dat
    settings-vr.dat
    recent.txt
    library.thumbs
    Game.state
    Game.statepng
    Game.buttons
    Game.standard-buttons
  screenshots/
```

The two Windows apps have separate general settings and mappings but use the same ROM library and, by default, the same saves and per-game overrides. Legacy VB per-game overrides use `.buttons`; standard-mode overrides use `.standard-buttons`. Avoid running both apps against the same writable data at once. Settings → Folders can select custom locations. Back up the ROMs folder and any custom data folders before upgrading or moving folders.

Battery saves use `roms/Saves/` by default. Legacy root-level `.srm` files are migrated on Windows without replacing a conflicting destination. If both exist, the Saves copy is used and the original remains for manual review. If migration fails and no new save exists, the legacy file remains a read fallback. Custom Saves locations are honored. Save states are separate and remain in States (or its configured location).

Metadata is UTF-8 tab-separated data in `BoxArt/metadata.tsv`. Each identity is `id:<eight lowercase hex CRC32 digits>-<decimal ROM byte size>`. Identical ROM bytes share explicit ratings, categories and favorites; modified dumps may differ. Recognized base titles receive automatic categories from the original Virtual Boy release history (later re-releases do not change the original classification). Unknown titles remain unassigned. Defaults do not download data or write metadata files; explicit category edits override them and can also explicitly set Unassigned. Existing nonblank categories, scores and favorites are retained; a legacy blank category means no override. Older filename-keyed metadata is not automatically converted. Manual artwork, SRAM and other name-based files are not automatically renamed when a ROM is renamed.

Desktop writes stage a complete temporary file beside the destination before replacing it, so a failed write should not truncate an existing valid file. Failed SRAM writes are retried and reported; ordinary in-app close, game switch, Games/Saves folder change or quit is canceled if pending game progress cannot be written. Failed folder copies retain the existing destination file and source; successful replacement retains the existing backup convention. Thumbnail generation does not set a running game aside if SRAM saving or temporary state serialization fails. Save-state files and their companion previews/achievement progress are individually protected, not a single multi-file transaction. This is not a substitute for a backup. Forced termination and storage/device failures may still lose unsaved progress.

## Known limitations and testing

The release candidate underwent desktop and Meta Quest PC VR regression testing, a successful extended stability test, and controlled Windows save-write/read failure tests. The beta is not a guarantee of compatibility with all devices, ROM revisions or failure modes. Always keep backups of your own data.

- Virtual WarZone may exhibit graphical flashing beyond its main menu.
- Generated title-screen artwork varies by game. Use manual covers for poor captures.
- Other physical USB adapters, native Quest/Android, and other upstream platforms are outside this fork's verified target.
- Upstream update checks are disabled. Check this fork's release page manually.

Please report the version/commit, Windows desktop or PC VR, controller/adapter, steps to reproduce, and relevant log/error. Avoid sharing ROMs, credentials, or personal save data unnecessarily.

## Building and source

Clone this fork with its submodules. The Windows workflow builds both executables using CMake and Visual Studio 2022 and packages a ZIP. See [BUILDING.md](docs/BUILDING.md) for Windows build prerequisites and source instructions. See [the fork changelog](docs/FORK-CHANGELOG.md) for a summary of included changes. Use the release's corresponding source revision when building.

## Credits, support and license

This fork is built on [VBoy Color by yuk27](https://github.com/yuk27/VBoyColor). The existing Settings → Support page links to the original developer's support options, not a new donation destination for this fork.

Thanks to [VirtualBoyGo](https://github.com/CidVonHighwind/VirtualBoyGo) by CidVonHighwind and contributors, [Beetle VB](https://github.com/libretro/beetle-vb-libretro) and Mednafen, [Red Viper](https://github.com/skyfloogle/red-viper), [RetroAchievements](https://retroachievements.org) and rcheevos, and the original color-pack artists and library contributors. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for the upstream component credits and licenses.

VBoyColorQOL is distributed under the GNU GPL v3.0 ([LICENSE](LICENSE)); the Beetle VB core is GPL-2.0-or-later. Preserve license notices and provide the corresponding source when distributing binaries.
