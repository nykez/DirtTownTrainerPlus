# Trainer Plus for Dirt Town

A code mod for the [Dirt Town Mod Loader 2.0](https://github.com/veilednet/DirtTownModLoader) that runs next to the
[Dirt Town Trainer](https://github.com/veilednet/DirtTownTrainer) and adds what it does not have. **F11** in a site
opens its sheet (drawn in the loader's paper look).

- **Break rocks**: every broken rock within a radius of you (blasted, broken or dug out, moving or lying still) is
  hit by the game's own rock shot, the one the crusher's jaw fires, and breaks into 1 to 4 smaller pieces. Press
  again to break them smaller. Optionally rocks still bedded in the ground too. (It does not turn them into gravel:
  the blast's gravel share only acts on rock in the ground's grid, not on rock bodies.)
- **Fill a bed**: the hauler you drive, or a hook truck's tipper box (or the nearest one within 12 m), gets a load
  of any of the site's materials, by the game's own fill (the one a site file's `fill_m3` uses). Only your own
  machines, and off in a game with other players.

Game build **0.1.0 9b728dc85f75** only (Steam public, December 2026). Its `mod.toml` names that build, so the loader
leaves the mod off on any other; the DLL also checks the first bytes of every game routine it calls.
Single player, or the host of a game: as a guest it changes nothing.

## Build and install

Needs Visual Studio 2022 or newer with **Desktop development with C++**.

```bat
build.bat        builds build\trainer_plus.dll
install.bat      copies it and mod\mod.toml to <game>\mods\trainer_plus\ (close the game first)
```

Settings and keys: `Dirt Town\mod_configs\trainer_plus.ini` (written by the loader on the first start; `menu`,
`break rocks`, `fill bed`, `radius`, `max rocks`, `fill material`, `fill m3`). Log lines start with
`trainer_plus:` in `Dirt Town\mods\modloader.log`.

## Layout

```
src/game.h, game.cpp   every address of the game build, guarded reads, the calls into the game
src/main.cpp           the loader events: tick (does the work, main thread) and frame (the sheet)
mod/mod.toml           the loader's manifest: events, the game build, the settings
sdk/                   the loader's SDK (modloader.h of loader 2.0.4, paper.h, imconfig_game.h), MIT
third_party/imgui/     Dear ImGui 1.92.9 docking, the game's own version (MIT)
```

## How it finds the game's code

Found by reading `dirttown.exe` (build 9b728dc85f75) and from the loader's source; see the comments in
`src/game.h`. In short: the rocks are a list in the site (`+0x11938`, 0x480 bytes each, `+0x1BE` = loose), the
game's log line `needle: rock ...` prints their fields; `dirttown.exe+0xD13890` fires a shot (dynamite and the
crusher's jaw use it) and the crater code shrinks each piece by `1 - gravel_share` (`site+0x59E0`); the bed fill
is `+0x19D0C00`, as the loader's `kit_stable.cpp` calls it.
