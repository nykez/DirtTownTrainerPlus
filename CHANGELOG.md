# Changelog

## 0.5.0 - 2026-12-16

**Trainer Plus is now Dirt Town Casual.** Same tools, new name. It's made for players who don't have time to crush
every rock or load every bed by hand. Runs on the same game builds as 0.4.0, with the same Mod Loader (4.0.1 or newer
on 25c710534b58).

- The mod folder, DLL and settings file are now `mods\dirttown_casual`, `dirttown_casual.dll` and
  `mod_configs\dirttown_casual.ini`. The repo is now [nykez/DirtTownCasual](https://github.com/nykez/DirtTownCasual).
- **Your settings come with you.** The first time it loads, it copies your hotkeys, radius, rock limit, material and
  the other settings from `mod_configs\trainer_plus.ini`, then renames that file to `trainer_plus.ini.migrated`.
- If the old `mods\trainer_plus` is still installed, the log says so and a note in the first site asks you to delete
  it, because otherwise both mods load and both open on F11.

### Install

Needs the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) 4.0.1 or newer. Download
`DirtTownCasual-0.5.0.zip` below and drag its `mods` folder into the Dirt Town folder (Steam: right-click
Dirt Town > Manage > Browse local files). **Then delete the old `mods\trainer_plus` folder.** F11 in a site.

## 0.4.0 - 2026-12-14

Runs on Dirt Town 0.2.0 build 25c710534b58 (Steam public since 2026-12-13). The older 5c25db8fe242 and 9b728dc85f75
still work. Needs the Dirt Town Mod Loader 4.0.1 on the new build: 4.0.0 does not know it and leaves code mods off.

- **Destroy**: a new choice under Break rocks. Every rock that is out of the ground within the radius is taken off
  the site whole, in one press, by the game's own rock removal (the one it uses for a rock that rolls off the map).
  Nothing is left of it, no pieces and no gravel. A rock still in the ground is broken out of it first, as before.
  Singleplayer only, and only on 25c710534b58; elsewhere the rocks are broken smaller instead and the sheet says so.
- `destroy rocks = true` in `trainer_plus.ini` makes the `break rocks` hotkey destroy too.
- **Clear blast rock**: a tick box under Break rocks. With it on, the rock a dynamite blast throws is taken off the
  site as it flies, by the same removal as Destroy, for a few seconds around each charge that goes off. Rock the
  blast leaves in the ground stays. `clear blast rock = true` in `trainer_plus.ini` is the same switch.
  Singleplayer only, 25c710534b58 only.
- **Look around with the sheet open**: hold the right mouse button, off the sheet, and the camera has the mouse
  for as long as you hold it.
- **Fill a bed no longer lays solid rock.** The materials the game marks hard (rock, quartz) are left out of the
  list and the fill refuses them: the game's fill lays them like any other, but solid rock never flows, so the load
  could not be tipped out again. Pick the loose one instead (gravel, quartz_gravel). On 25c710534b58 only; the older
  builds' material tables were not looked at.
- **Loosen it**: a bed that already holds solid rock shows how much, and a button turns it into its loose material
  (quartz becomes quartz_gravel) where it lies. Nothing is added or taken. Singleplayer only, 25c710534b58 only.
- The table has a column for 25c710534b58: the site's rocks, containers and machines moved, machines' own fields
  moved 0x20, and a machine's bed info and position are further down its vtable.
- The bundled loader SDK header is the 4.0.1 one (still API 5).

### Install

Needs the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) 4.0.1 or newer. Download
`DirtTownTrainerPlus-0.4.0.zip` below and drag its `mods` folder into the Dirt Town folder (Steam: right-click
Dirt Town > Manage > Browse local files). Replace the old `mods\trainer_plus` when asked. F11 in a site.

## 0.3.0 - 2026-12-11

Runs on Dirt Town 0.2.0 build 5c25db8fe242 (Steam public and staging since 2026-12-10). 0.1.0 9b728dc85f75 still
works. Tested with the Dirt Town Mod Loader 2.4.0.

- Every game address now comes from a table with one column per game build. The mod picks the column for the build
  the loader reports, and checks each game routine's first bytes before it calls it.
- Your position is read with the build's own machine position slot. Loader 2.4.0's `PlayerPos` reads the old
  slot, which on 5c25db8fe242 gives (0, 0, 0) wherever you stand. That made Break rocks work around the map origin.
- Fill a bed: on 0.2.0 the hauler fill also takes the beds of the game's own format-2 mod machines. It asks each
  machine for its bed, the same way the game does.
- With loader 2.3.1 or newer, the multiplayer checks use the loader's `Session` instead of reading the site.
- Supports the loader's hot reload (2.4.0, modder mode): `MLUnload` gives the mouse back.
- The bundled loader SDK header is now the 2.4.0 one (API 5).

### Install

Needs the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) (tested with 2.4.0). Download
`DirtTownTrainerPlus-0.3.0.zip` below and drag its `mods` folder into the Dirt Town folder (Steam: right-click
Dirt Town > Manage > Browse local files). Replace the old `mods\trainer_plus` when asked. F11 in a site.

## 0.2.1 - 2026-12-08

- On foot, the menu no longer says "No known bed on walker" in red: it just says no bed is near.
- Hints for a greyed-out button are grey now; red is only for multiplayer reasons.
- The guide in the zip has the singleplayer warning and example hotkeys.

### Install

Needs the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) (tested with 2.0.4). Download
`DirtTownTrainerPlus-0.2.1.zip` below and drag its `mods` folder into the Dirt Town folder (Steam: right-click
Dirt Town > Manage > Browse local files). F11 in a site.

## 0.2.0 - 2026-12-08

First public release. For Dirt Town 0.1.0 build 9b728dc85f75 (Steam public) with the Dirt Town Mod Loader 2.0.

- **Break rocks**: every broken rock within a radius of you (moving, or lying still after the game parked it) is
  hit by the game's own rock shot, the crusher jaw's, and breaks into 1 to 4 smaller pieces. Optionally rocks
  still in the ground too. Up to 200 a press, two a tick.
- **Fill a bed**: a hauler, or a hook truck's tipper box, filled with any of the site's materials by the game's own
  fill (the one a site file's `fill_m3` uses). Your own machines only; off in a game with other players.
- A paper sheet on F11 in the Mod Loader's look; a button that cannot be used says why.
- Checks the game build and the first bytes of every game routine it calls; on any other build it stays off.

### Install

Needs the [Dirt Town Mod Loader 2.0](https://github.com/veilednet/DirtTownModLoader) or newer. Download
`DirtTownTrainerPlus-0.2.0.zip` below and drag its `mods` folder into the Dirt Town folder (Steam: right-click
Dirt Town > Manage > Browse local files). F11 in a site.
