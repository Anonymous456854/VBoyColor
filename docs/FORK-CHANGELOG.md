# Windows controller-focused fork — development changelog

Release name and version are pending final regression testing. This
records the included development changes, not a claim of a published
or certified release.

- GPA raw joystick support, controller profiles, recovery, VR pointer behavior and menu opening chord.
- Removed upstream updater and About; revised sidebar, Support, clock and button hints.
- Bundled Virtual Color Breakout (18 color packs total), base-game pack filenames, preserved CRC/size aliases and normalized title matching shared by Library and gameplay.
- Square four-column library, List/Card toggle, scores, categories, favorites, independent Recents (10), direct sorting and search, manual cover priority, compact badges and aligned color-pack dots.
- ROM-content metadata, default Saves subfolder and non-overwriting legacy SRAM migration on Windows.
- Reusable artwork/icon textures, visible-row rendering, cached measurements, improved folder reload and stale-result handling.
- First-use GPA warning, navigation/input isolation, safer individual file replacement, SRAM retry and failure handling, folder-copy protection.
- Updated README and bundled instructions.
- Compact menu-only successful save-state confirmation, smooth search icon, release-based Select/Edit chord handling, and independently saved controller-mode mappings/hotkeys (settings v32).

- Successful state loading resumes silently, including via desktop hotkeys; failures remain visible.

- Stable Library startup position during background metadata sorting; configurable 12/24-hour clock with Small (upstream), Medium and Large sizes, defaulting to Small and 24-hour (settings format 33).

- Compact six-row List view with square artwork and separate title, region and metadata lanes; catalogue-based remote cover matching across common ROM filename suffixes.

- Automatic categories for recognized original releases, canceled games and known homebrew; explicit categories (including Unassigned) override defaults. Scores and favorites are never inferred. Guard invalid binding indices, avoid repeat blocked thumbnail-queue scans and unchanged subtitle glyph work.
