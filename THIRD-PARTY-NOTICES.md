# Third-party notices

Dirt Town Casual includes code from these projects. Both are under the MIT license; their full license texts are in
the files named below and are shipped in every release zip as `THIRD-PARTY-NOTICES.txt`.

| What | Where in this repository | License | Copyright |
|---|---|---|---|
| [Dear ImGui](https://github.com/ocornut/imgui) 1.92.9 (docking branch), compiled into `dirttown_casual.dll` | `third_party/imgui/` | MIT, `third_party/imgui/LICENSE.txt` | Copyright (c) 2014-2026 Omar Cornut |
| [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) SDK headers (`modloader.h`, `paper.h`, `imconfig_game.h`) | `sdk/` | MIT, `sdk/LICENSE-modloader.txt` | Copyright (c) 2026 veilednet |

Dirt Town Casual contains no files of Dirt Town itself. It calls routines of `dirttown.exe` while the game runs, at
addresses found by reading the game and from the Mod Loader's source (see `src/game.h`).
