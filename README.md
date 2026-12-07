# huxley-recomp

## About the project
A fully buildable source reconstruction of `HuxleyMMOGame.exe`, the client executable of the MMO shooter
**Huxley** (Webzen, 2010).

The game code was recompiled from the retail executable and runs on a port of Unreal Engine 3 brought forward to
the engine build the retail game uses (**3240**). The result is a drop-in replacement for the retail exe that plays
with the original game content.

## Requirements
- Windows
- Visual Studio 2026 (Community or Build Tools), *Desktop development with C++* workload with the
  **MSVC x86 build tools**, a Windows SDK and **C++ ATL for latest build tools**
- Python 3.8 or newer on `PATH`
- The retail Huxley game client (only to run the exe, not to build it)
- A UE3 `Development` tree holding the commercial SDK files this repository does not include:

| Library | Vendor | Where in the UE3 tree |
|---|---|---|
| FaceFX 1.7 SDK, FxCG, FxAnalysis and FaceFX Studio sources | OC3 Entertainment | `External\FaceFX\`, `Src\Engine\FaceFX\`, `Src\UnrealEd\FaceFX\` |
| Fonix speech analysis (prebuilt `FxAnalysis_Unreal_Release.lib`, `FxAnalysisFonix.h`) | Fonix, shipped with FaceFX | `External\FaceFX\FxAnalysis\` |
| LZO Professional (`lzopro.lib` and headers) | Oberhumer | `External\lzopro\` |
| Bink texture helpers (`BinkTextures*`) | RAD Game Tools | `Src\Engine\Bink\Src\` |

The exact files, with sizes and SHA-256 hashes, are listed in `Tools/commercial_deps.txt`. Every other header,
library and SDK the build needs is in the repository (`External/`, `ThirdParty/`, each library with its license
files). The Bink and SpeedTree runtimes are the `binkw32.dll` and `SpeedTreeRT.dll` the retail client ships.

## How to build
1) Install the above requirements and clone the repo
2) Open `cmd` or PowerShell (not an x64 developer prompt) in the repo folder and run
   `fetch_deps.cmd <path-to-Development\External>`. It checks every file listed in `Tools/commercial_deps.txt`
   (`Src` is taken from the folder next to `External`, or pass `--src <path>`), copies nothing if one is missing or
   different, and otherwise copies them into the repo (they are git-ignored)
3) Run `build.cmd` (it stops with a message if step 2 was skipped)
4) The result is in `out\Binaries`: `HuxleyMMOGame.exe`, `HuxleyMMOGame.pdb` and the runtime DLLs the retail
   client does not ship (wxWidgets, nvtt, cudart, libresample, msvcp140, vcruntime140)

`build.cmd` builds FaceFX, the engine modules and the game code, then links. Every run is a full rebuild
(about 3.5 GB of disk space for intermediate files). The log is `out\build.log`. Options: `--out DIR` for another
output folder.

## How to run
1) Close the game. In the client's `Binaries` folder, rename the original `HuxleyMMOGame.exe` to
   `HuxleyMMOGame.retail.exe`
2) Copy everything from `out\Binaries` into the client's `Binaries` folder
3) Start the game as usual

```
Do not copy msvcr80.dll / msvcp80.dll next to the exe: it loads the VC80 runtime from WinSxS through its
manifest (a local copy causes error R6034). The retail installer already installs that runtime.
To go back, restore HuxleyMMOGame.retail.exe as HuxleyMMOGame.exe.
```

Working on a copy of the client folder instead of your main install is recommended.

## Repository layout
| Path | What |
|---|---|
| `build.cmd`, `build_all.py` | one-command build |
| `fetch_deps.cmd`, `Tools/commercial_deps.*` | copies in the commercial SDK files (file list with hashes, port patches) |
| `Src/` | engine C++ source (UE3, build 3240 port): the modules the exe links. UnrealScript comes from the retail `.u` packages |
| `recomp/` | reconstructed Huxley game code |
| `External/`, `ThirdParty/` | third-party SDK headers, sources and libraries the build reads, with their license files |
| `Tools/` | build scripts |

## Disclaimer
Not affiliated with or endorsed by Webzen or Epic Games. All trademarks belong to their owners. A legitimately
installed retail client is required to run the game; no game content is included.
