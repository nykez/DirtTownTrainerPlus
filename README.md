# Dirt Town Casual

[![build](https://github.com/nykez/DirtTownCasual/actions/workflows/build.yml/badge.svg)](https://github.com/nykez/DirtTownCasual/actions/workflows/build.yml)
[![release](https://img.shields.io/github/v/release/nykez/DirtTownCasual)](https://github.com/nykez/DirtTownCasual/releases/latest)
[![license](https://img.shields.io/github/license/nykez/DirtTownCasual)](LICENSE)

<img src="docs/images/sheet.png" alt="Dirt Town Casual in game" width="340" align="right">

> [!IMPORTANT]
> **You need the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) for this to work.**
> Dirt Town Casual is a mod for the loader, it does nothing on its own. Install the loader first (4.0.1 or newer for the
> current game build).

For when you don't have time to crush every rock or load every bed by hand. Clear rocks out of the way and fill
truck beds with any material, from an in-game menu. Press **F11** in a site.

*Formerly Trainer Plus. Updating from it? See [Coming from Trainer Plus](#coming-from-trainer-plus).*

**Break rocks** - smashes every broken rock around you into smaller pieces, using the same rock shot the crusher
uses. Hit it again to break them down further. You can also have it go after rocks that are still in the ground.

**Destroy** - don't feel like pressing it over and over? Switch Break rocks to Destroy and every rock that's out of
the ground around you is removed outright in one press. Nothing is left behind, no pieces and no gravel.

**Clear blast rock** - tick the box and the rock your dynamite throws is removed as it flies, so a blast leaves a
crater and no boulders to chase. Rock the blast leaves in the ground stays.

**Fill a bed** - pick a material (gravel, sand, dirt, topsoil, ore, whatever the map has) and an amount, and
your hauler or hook truck tipper gets filled with it. Stops when the bed is full. Solid rock and quartz aren't
on the list, since a solid load never tips back out. If a bed already has one in it, the menu offers to loosen it.

### [⬇ Download the latest release](https://github.com/nykez/DirtTownCasual/releases/latest)

Inspired by veilednet's [Dirt Town Trainer](https://github.com/veilednet/DirtTownTrainer). This is a separate,
unofficial mod: it works alongside the Trainer but doesn't need it, and isn't part of it.

<br clear="right">

## Install

1. Install the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) if you haven't
   ([Nexus](https://www.nexusmods.com/dirttown/mods/87)). It's just a `version.dll` next to `dirttown.exe`.
2. Grab `DirtTownCasual-x.x.x.zip` from [releases](https://github.com/nykez/DirtTownCasual/releases/latest).
3. In Steam, right click Dirt Town > Manage > Browse local files.
4. Drag the `mods` folder from the zip into that folder. You should have `Dirt Town\mods\dirttown_casual\dirttown_casual.dll`.
   (Dropping the whole zip into the `mods` folder works too.)
5. Start the game, load a site, press F11.

To uninstall, delete `mods\dirttown_casual`.

### Coming from Trainer Plus

This mod used to be called Trainer Plus. Delete the old `Dirt Town\mods\trainer_plus` folder, or both will load and
both will answer F11. Your settings come with you: the first time Dirt Town Casual loads, it copies them from
`mod_configs\trainer_plus.ini` into `mod_configs\dirttown_casual.ini` and renames the old file to
`trainer_plus.ini.migrated`.

### Which game version?

It works on game build **25c710534b58** (Dirt Town 0.2.0, the Steam public branch since December 13) and on the
older **5c25db8fe242** and **9b728dc85f75**. You can see the build on the main menu. On any other build it just
stays off and doesn't touch anything. When the game updates I'll put out a new version.

The loader has to know your game build too: 25c710534b58 needs Mod Loader 4.0.1 or newer. Destroy only works on
25c710534b58; on the older builds rocks are broken smaller instead.

## Settings

The loader makes `Dirt Town\mod_configs\dirttown_casual.ini` the first time it runs. Open it in Notepad to change
the menu key or add hotkeys, so you can break rocks or fill a bed without opening the menu:

```ini
menu = F11
break rocks = Numpad1
fill bed = Numpad2
```

Changes apply right away, no restart. Keys can be things like `F11`, `Numpad1`, `Ctrl+B`, `PageUp`, or `none`.
The numpad keys are free; most letters are already used by the game.

## Multiplayer

> [!WARNING]
> This was built for singleplayer and probably doesn't work 100% in multiplayer. Use it there at your own risk.

- If you're a guest in someone else's game, it won't do anything. The host is in charge.
- If you're hosting, breaking rocks goes through the same code as normal blasting, so it should sync to everyone
  (not tested with other players yet).
- Filling a bed and Destroy are turned off in multiplayer for now, I'm not sure they sync to other players yet.
  With Destroy picked, rocks are just broken smaller there.
- Other players don't need the mod to join you.

## Problems?

If something's off, check `Dirt Town\mods\modloader.log` for lines starting with `dirttown_casual:` and open an
[issue](https://github.com/nykez/DirtTownCasual/issues) with that log attached (and
`%APPDATA%\Dirt Town\dirttown.log` if the game crashed). If the menu says "No known bed on ..." for a truck,
tell me which one and I'll look at adding it.

## Building it yourself

You need Visual Studio 2022 or newer with "Desktop development with C++". Everything else is in the repo.

```
build.bat      builds build\dirttown_casual.dll
install.bat    copies it into your game folder (close the game first)
package.ps1    makes the release zip in dist\
```

GitHub Actions builds every push, and pushing a `v*` tag makes a release.

The code is small: `src/game.cpp` has everything that talks to the game (a table of addresses per game build, with
notes on where each one came from), and `src/main.cpp` is the menu and the loader hooks. It doesn't patch the game,
it only uses the loader's `tick` and `frame` events and calls the game's own functions.

## Credits

- [veilednet](https://github.com/veilednet) for the Mod Loader, its SDK and paper UI style, and the Dirt Town
  Trainer, which a lot of this builds on.
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut.

MIT licensed, see [LICENSE](LICENSE). Bundled third party code is listed in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Not affiliated with the Dirt Town developers.
