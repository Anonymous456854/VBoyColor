# Building VBoyColorQOL (Windows x64)

VBoyColorQOL distributes two Windows applications. Other upstream platforms are
not part of this beta's supported distribution.

| CMake target / executable | Purpose |
|---|---|
| VBoyColor / VBoyColor.exe | Desktop window; no headset required |
| VBoyColorVR / VBoyColorVR.exe | Windows OpenXR PC VR; connected headset required |

## Prerequisites

- Visual Studio 2022 with Desktop development with C++.
- CMake 3.22 or newer, Git and internet access for build dependencies.
- A Vulkan-capable graphics driver; a configured OpenXR runtime for PC VR.

No separately installed Vulkan SDK is needed. CMake fetches the pinned
dependencies and the Beetle VB core is a pinned git submodule.

## Build the matching release

```sh
git clone --recursive https://github.com/Anonymous456854/VBoyColorQOL.git
cd VBoyColorQOL
git checkout v1.0.0-beta.12.5
git submodule update --init --recursive
cmake -B build-pc -A x64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DVBGO_PRERELEASE=beta.12.5
cmake --build build-pc --config Release --target VBoyColor VBoyColorVR --parallel
```

The executables are in `build-pc/Release/`. Keep their DLLs and colorpacks
directory next to them. Put your own legally obtained ROMs in `roms/`.
See the main README for controller setup and recovery.

The Windows GitHub Actions workflow packages the two applications, bundled
instructions, license notices and the 18 color packs. Normal branch builds
use development version strings; tagged pre-release builds use the tag's
pre-release label. The initial beta release branch also builds with the exact
`beta.12.5` label. The draft release is not published automatically.

The accompanying source archive contains the matching tracked project files
and pinned Beetle VB submodule source, with revision information. CMake fetches
other build dependencies at their declared revisions. GitHub's standard
source archive alone does not include the submodule.

For the original project's other platforms and developer documentation, see
[upstream VBoy Color](https://github.com/yuk27/VBoyColor).
