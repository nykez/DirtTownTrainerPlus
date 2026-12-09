# Trainer Plus for Dirt Town

[![build](https://github.com/nykez/DirtTownTrainerPlus/actions/workflows/build.yml/badge.svg)](https://github.com/nykez/DirtTownTrainerPlus/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/nykez/DirtTownTrainerPlus)](https://github.com/nykez/DirtTownTrainerPlus/releases/latest)
[![license](https://img.shields.io/github/license/nykez/DirtTownTrainerPlus)](LICENSE)

<img src="docs/images/sheet.png" alt="The Trainer Plus sheet in game: Break rocks with radius and count sliders, and Fill a bed with the site's materials" width="360" align="right">

Extra tools for [Dirt Town](https://store.steampowered.com/search/?term=Dirt%20Town), on a paper sheet in the
game's own look. A code mod for the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader); it runs
on its own or next to the [Dirt Town Trainer](https://github.com/veilednet/DirtTownTrainer).

**[Download the latest release](https://github.com/nykez/DirtTownTrainerPlus/releases/latest)** · press **F11** in
a site.

## What it does

### Break rocks

Every broken rock within a radius of you (blasted, broken off, or dug out; moving or lying still) is hit by the
game's own rock shot, the one the crusher's jaw fires, and breaks into 1 to 4 smaller pieces. Press again to break
them smaller still. With **Also in the ground** it breaks rocks still bedded in the ground as well.

- Radius 2 to 60 m, up to 200 rocks a press. The sheet counts the broken rocks and the rocks in the ground around you.
- Two shots a tick, the nearest rock first (each takes the game 0.1 to 0.4 ms), so a big press does not stall a frame.
- Each shot goes through the game's own code, so the pieces, their physics, the save and the other players'
  games follow as they do for the crusher.

### Fill a bed

Pick one of the site's materials (gravel, sand, dirt, topsoil, clay, rock, quartz, ore ...) and an amount, and the
bed is filled with it the game's own way: the same fill the game uses for a site file's `fill_m3`.

- **A hauler**, or **a hook truck's tipper box**: the one you drive, else the nearest within 12 m.
- The game stops at a full bed; the sheet shows what is aboard.
- Only machines of yours. Off in a game with other players (see [Multiplayer](#multiplayer)).

A button that cannot be used says why, in red, under it.

<br clear="right">

## Requirements

| | |
|---|---|
| **Dirt Town** | 0.1.0, game build **9b728dc85f75** (the Steam public branch since December 2026). The build is shown on the main menu and on line 2 of `Dirt Town\mods\modloader.log`. |
| **Dirt Town Mod Loader** | **2.0 or newer**: `version.dll` next to `dirttown.exe`. [GitHub](https://github.com/veilednet/DirtTownModLoader) · [Nexus](https://www.nexusmods.com/dirttown/mods/87) |
| **Windows** | 10 or 11, 64-bit. Nothing else to install (the C runtime is built in). |
| Dirt Town Trainer | Not needed. Both work side by side. |

On any other game build Trainer Plus stays off and changes nothing: its `mod.toml` names the one build it is for
(so the loader does not even start it elsewhere), and the DLL checks the first bytes of every game routine it
calls before it calls any. When the game updates, a new release follows.

## Installation

1. **Install the Mod Loader** if you have not yet (its own download, see above).
2. **Download** `DirtTownTrainerPlus-<version>.zip` from the
   [latest release](https://github.com/nykez/DirtTownTrainerPlus/releases/latest).
3. **Open the game folder**: in Steam, right-click Dirt Town › Manage › Browse local files (the folder with
   `dirttown.exe`).
4. **Drag the zip's `mods` folder into the game folder**, or drop the whole zip into `Dirt Town\mods\` (the loader
   reads zips). You should end up with:
   ```
   Dirt Town\mods\trainer_plus\trainer_plus.dll
   Dirt Town\mods\trainer_plus\mod.toml
   ```
5. **Start the game**, load a site and press **F11**.

`Dirt Town\mods\modloader.log` should have the line
`trainer_plus: build 9b728dc85f75: all 4 game routines where expected`.

**Update:** replace the files (or the zip) with the new release's. **Uninstall:** delete `Dirt Town\mods\trainer_plus`
(and `Dirt Town\mod_configs\trainer_plus.ini` if you like). What you broke and laid stays in your save, as the game
made it.

## Using it

| Key | |
|---|---|
| **F11** | Open or close the sheet. The mouse is the sheet's while it is open. |
| *break rocks* | No key by default: breaks the rocks around you without opening the sheet. |
| *fill bed* | No key by default: fills the bed without opening the sheet. |

Keys and the sheet's last choices are kept in `Dirt Town\mod_configs\trainer_plus.ini`, written by the loader the
first time the mod loads. Edit it in Notepad; the game picks up a saved change within a second.

| Setting | Default | |
|---|---|---|
| `menu` | `F11` | the sheet's key |
| `break rocks` | `none` | a key for Break rocks |
| `fill bed` | `none` | a key for Fill a bed |
| `radius` | `15` | Break rocks: metres around you, 2 to 60 |
| `max rocks` | `40` | Break rocks: at most this many a press, 1 to 200 |
| `include rocks in the ground` | `false` | Break rocks: also rocks still bedded in the ground |
| `fill material` | `gravel` | Fill a bed: a material name from the game's `materials.toml` |
| `fill m3` | `6` | Fill a bed: cubic metres, 0.5 to 40 |

Keys are written as `F11`, `Ctrl+G`, `Alt+B`, `PageUp`, `Up or O`, or `none`. A key without Ctrl or Alt does not
fire while Ctrl or Alt is held. F1, F2, F7, F8 and F9 are the game's; the Dirt Town Trainer uses Insert, Delete,
End, Home, Page Up/Down, Backspace and F2 to F6; the loader uses F10.

## Multiplayer

- **As a guest** in someone else's game Trainer Plus changes nothing: the host decides what is on the site.
- **As the host**, Break rocks works: the game sends its rock shots to the other players as it does the crusher's.
- **Fill a bed is off in any game with other players**, host or guest: the fill is the one the game uses when it
  builds a site, and nothing shows that it reaches the other players' games.
- The game lets players join only when their game data matches. Trainer Plus adds no game files, so it does not
  change that; the other players do not need it.

## Troubleshooting

| | |
|---|---|
| F11 does nothing | Is there a `trainer_plus:` line in `Dirt Town\mods\modloader.log`? If not, check the folder layout above and that the Mod Loader is installed. The sheet only opens in a site. |
| "not build 9b728dc85f75" in the log or on the sheet | The game has updated. Trainer Plus stays off until a release for the new build. |
| A button is greyed out | The red line under it says why: no rocks of that kind in the radius, no bed near you, a machine that is not yours, a game with others. |
| "No known bed on …" | That machine's bed is not supported yet. Please open an issue with the name and the `+0x…` number shown. |
| Anything else | Open an [issue](https://github.com/nykez/DirtTownTrainerPlus/issues) and attach `Dirt Town\mods\modloader.log` and `%APPDATA%\Dirt Town\dirttown.log`. |

## Building from source

You need **Visual Studio 2022 or newer** (Community is free) with the **Desktop development with C++** workload.
Nothing else: Dear ImGui and the loader's SDK are in the repository.

```bat
git clone https://github.com/nykez/DirtTownTrainerPlus.git
cd DirtTownTrainerPlus
build.bat                 :: build\trainer_plus.dll (finds Visual Studio itself)
install.bat               :: copies it and mod\mod.toml into the Steam game folder (close the game first)
install.bat "D:\Games\Dirt Town"
powershell -ExecutionPolicy Bypass -File package.ps1   :: dist\DirtTownTrainerPlus-<version>.zip
```

Every push is built by [GitHub Actions](.github/workflows/build.yml) (the zip is kept as a workflow artifact). A tag
`v<version>` matching `version` in `mod/mod.toml` publishes a release with the zip and its SHA-256, and the
version's section of [CHANGELOG.md](CHANGELOG.md) as its notes.

### Layout

```
src/game.h, game.cpp   every address of the game build, guarded memory reads, the calls into the game
src/main.cpp           the loader's events: tick (does the work, on the game's main thread) and frame (the sheet)
mod/mod.toml           the loader's manifest: the game build, the events, the settings
mod/README.txt         the players' guide in the release zip
sdk/                   the Mod Loader's SDK: modloader.h (2.0.4), paper.h, imconfig_game.h (MIT)
third_party/imgui/     Dear ImGui 1.92.9 docking, the game's own version, built with the game's config (MIT)
tools/vsenv.bat        finds Visual Studio
build.bat, install.bat, package.ps1
```

### How it works

Trainer Plus never patches the game's code. It asks the loader for two events: `tick` (the game's main thread,
where it calls game routines) and `frame` (the game's Dear ImGui frame, where it draws the sheet in the loader's
paper style). Everything it knows about the game was found by reading `dirttown.exe` build 9b728dc85f75 and from
the Mod Loader's source; the details are in the comments of [`src/game.h`](src/game.h) and
[`src/game.cpp`](src/game.cpp):

- **Rocks** are a list in the site (`site+0x11938`, 0x480 bytes each). The game's own `needle: rock …` log line
  prints their fields: the physics body at `+0x00`, half extents at `+0x10`, volume at `+0x20`, "dynamic" at
  `+0x1BE` (the game parks a rock, turning it off, three seconds after it stops), "emerged" (out of the ground) at
  `+0x2BC`.
- **Break rocks** calls `dirttown.exe+0xD13890`, the routine that fires a shot (dynamite and the crusher's jaw use
  it), with the crusher's parameters: centred on the rock, bodies only, no crater and no soil thrown.
- **Fill a bed** calls the game's fills `+0x118EF70` (hauler) and `+0x118F470` (tipper box), the ones a site file's
  `fill_m3` uses; `+0x278A10` reads what is aboard.

To port it to a new game build, each routine and offset in `src/game.cpp` has to be found again in the new
`dirttown.exe` (the strings the game logs, such as `needle: rock`, `hauler` and `tipper` lead to them), then the
build id in `src/game.h` and `mod/mod.toml` updated.

## Credits and license

- [veilednet](https://github.com/veilednet) for the Dirt Town Mod Loader, its SDK and paper style, and the Dirt
  Town Trainer, whose findings this builds on.
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut.

Trainer Plus is under the [MIT license](LICENSE). The bundled Dear ImGui and Mod Loader SDK are MIT too:
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Not affiliated with the makers of Dirt Town; it contains none of
the game's files.
