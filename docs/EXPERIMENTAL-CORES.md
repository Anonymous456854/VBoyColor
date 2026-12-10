# Experimental alternate core: Shrooms

This branch is separate from PR #22. The built-in Beetle VB remains the default. The Shrooms adapter is an independent Windows-only experiment; no Shrooms implementation or DLL is bundled. Upstream: https://git.virtual-boy.com/PVB/shrooms-vb-core (API inspected at main, Oct 19 2026 revision 6e9b727b31). No redistribution license was confirmed; obtain permission before distributing a combined build or upstream DLL.

## Local testing (Windows x64)

Use a locally obtained upstream source checkout that you are permitted to build. With Visual Studio 2022 C++ build tools and CMake installed, from this branch's repository root:

```powershell
cmake -S tools/shrooms-dll -B build-shrooms -A x64 -DSHROOMS_SOURCE_DIR=C:/path/to/shrooms-vb-core
cmake --build build-shrooms --config Release
```

Place the resulting build-shrooms/Release/shrooms-vb-core.dll next to the experimental VBoyColor.exe and VBoyColorVR.exe before starting the app. Only load a DLL you built from trusted source. The normal Windows CI artifact does not contain it. If absent/incompatible, the menu says DLL missing and Shrooms launch fails explicitly instead of testing the wrong core.

- Settings > Emulation (experimental) > Default core: Beetle VB or Shrooms.
- Game details > Emulation (next launch) > Core: Use global default, Beetle VB, or Shrooms.
- Close and relaunch the game for a change. Movie playback forces Beetle.
- Preferences are separate text files (global emulation-core.txt in Settings; per-game BoxArt/<ROM stem>.core). No binary settings or metadata migration.
- Shrooms uses isolated <ROM stem>.shrooms.srm battery saves (64 KiB experimental). Existing Beetle SRAM and states are not reused or overwritten. Do not copy incompatible states.
- Two-eye native video and stereo audio are bridged to the existing worker/render/audio pipeline. Audio uses basic rate conversion. Shrooms lacks Beetle's custom tile tags, serialization and achievement memory integration: no tile color packs, layer Auto/Multicolor, save states, achievements or recording on Shrooms. The UI may retain global palette selections; use Tint or Gradient for visual tests. Pending title thumbnails pause while Shrooms is active and continue with Beetle when it is no longer active.
- Test a known-good ROM and a problematic ROM; verify left/right eye order, audio, every input, reset, battery-save persistence, close/resume, and switch back to Beetle. Native Android is out of scope; core selectors are hidden there and the Windows-only preferences are ignored.
