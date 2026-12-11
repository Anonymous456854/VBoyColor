# Windows controller-focused fork — development changelog

Release name and version are pending final regression testing. This
records the included development changes, not a claim of a published
or certified release.

- GPA raw joystick support, controller profiles, recovery, VR pointer behavior and menu opening chord.
- Removed upstream updater and About; revised sidebar, Support, clock and button hints.
- Bundled Virtual Color Breakout (18 color packs total), renamed selected bundled packs without removing compatibility aliases.
- Square four-column library, List/Card toggle, scores, categories, favorites, independent Recents (10), direct sorting and search, manual cover priority, compact badges and aligned color-pack dots.
- ROM-content metadata, default Saves subfolder and non-overwriting legacy SRAM migration on Windows.
- Reusable artwork/icon textures, visible-row rendering, cached measurements, improved folder reload and stale-result handling.
- First-use GPA warning, navigation/input isolation, safer individual file replacement, SRAM retry and failure handling, folder-copy protection.
- Updated README and bundled instructions.
- Compact menu-only successful save-state confirmation, smooth search icon, release-based Select/Edit chord handling, and independently saved controller-mode mappings/hotkeys (settings v32).

Excluded experiments: WarZone CPU/VIP work (#2/#3/#5), alternate Shrooms
core (#23), adaptive thumbnail framing (#25). The generated art style
from #24 remains.
