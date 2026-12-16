DIRT TOWN CASUAL (formerly Trainer Plus)
https://github.com/nykez/DirtTownCasual

For when you don't have time to crush every rock or load every bed by hand. Tools on a paper sheet
in the game's own look. F11 in a site opens it.

COMING FROM TRAINER PLUS
  Delete the old Dirt Town\mods\trainer_plus folder, or both load and both answer F11. Your
  settings come with you: on its first load this mod copies them from mod_configs\trainer_plus.ini
  and renames that file to trainer_plus.ini.migrated.

  Break rocks   every broken rock around you (blasted, broken off or dug out) is hit by the game's own
                rock shot, the one the crusher's jaw fires, and breaks into smaller pieces. Press again
                to break them smaller still. Optionally rocks still in the ground too.
  Destroy       instead of breaking them: every rock out of the ground around you is taken off the
                site whole, in one press, the game's own way. Nothing is left of it.
  Clear blast rock   a tick box: the rock a dynamite blast throws is taken off the site as it
                flies. Rock the blast leaves in the ground stays. 25c710534b58, singleplayer.
  Fill a bed    pick a material (gravel, sand, dirt, topsoil, ore ...) and an amount: the hauler you
                drive, or a hook truck's tipper box, is filled with it the game's own way.

WHAT YOU NEED
  - Dirt Town 0.2.0, game build 25c710534b58 (the Steam public branch since 13 December 2026), or the
    older builds 5c25db8fe242 and 9b728dc85f75. The build is on the main menu and on line 2 of
    Dirt Town\mods\modloader.log. On any other build the mod stays off and tells you so; it changes
    nothing.
  - The Dirt Town Mod Loader (version.dll next to dirttown.exe), 4.0.1 or newer for 25c710534b58:
    https://github.com/veilednet/DirtTownModLoader
  - Windows 10 or 11, 64-bit. Nothing else to install.
  The Dirt Town Trainer is not needed. Both run side by side.

INSTALL
  1. Install the Mod Loader first, if you have not (its own download).
  2. In Steam: right-click Dirt Town > Manage > Browse local files. That is the folder with
     dirttown.exe in it.
  3. Drag the "mods" folder from this zip into that folder (or drop the whole zip into its mods
     folder: the loader reads zips too). You should end up with
         Dirt Town\mods\dirttown_casual\dirttown_casual.dll
         Dirt Town\mods\dirttown_casual\mod.toml
  4. Start the game and load a site. Press F11.

USE
  F11            open or close the sheet (the mouse is the sheet's while it is open)
  Break rocks    set the radius and how many rocks at most, then "Break them". "Also in the ground"
                 includes rocks still bedded in the ground.
  Destroy        pick "Destroy" instead of "Break smaller", then "Destroy them": the rocks out of the
                 ground are gone in one press, with no pieces and no gravel left. A rock still in the
                 ground is broken out of it first; press again for its pieces. Game build
                 25c710534b58 only; on the older builds rocks are broken smaller instead.
  Fill a bed     sit in a hauler, or in a hook truck carrying a tipper box (or stand next to one),
                 pick a material and an amount, then "Fill with ...". The game stops at a full bed.
                 Hard materials (rock, quartz) are not offered: solid rock never tips out of a
                 bed. A bed that already holds some shows "Solid, will not tip" and a button
                 that turns it into its loose material (quartz_gravel, gravel) where it lies.
  A button that cannot be used says why, in red, under it.
  The sheet has the mouse while it is open: hold the right mouse button, off the sheet, to turn
  the camera.

SETTINGS
  Dirt Town\mod_configs\dirttown_casual.ini, written by the loader the first time the mod loads. Open it
  in Notepad, change what is after the = sign and save: the game picks it up within a second.
    menu = F11                       the key that opens the sheet
    break rocks = none               a key that breaks the rocks around you without the sheet
    fill bed = none                  a key that fills the bed without the sheet
    destroy rocks = false            true: that key (and the sheet) destroys rocks instead
    radius, max rocks, include rocks in the ground, fill material, fill m3   what the sheet last used
  Keys are written like F11, Numpad1, Ctrl+B, PageUp, "none" for no key. The numpad keys are free;
  most letters are already used by the game.

MULTIPLAYER
  Built for singleplayer: it probably doesn't work 100% in multiplayer. Use it there at your own risk.
  As a guest in someone else's game nothing is changed (the host decides). As the host, Break rocks
  works (the game sends its rock shots to the other players); Fill a bed and Destroy are off in any
  game with other players, because nothing says they reach their games.

IF SOMETHING IS WRONG
  Dirt Town\mods\modloader.log: lines starting with "dirttown_casual:" say what it found and did.
  Please attach that file (and %APPDATA%\Dirt Town\dirttown.log) to a GitHub issue.

UNINSTALL
  Delete the Dirt Town\mods\dirttown_casual folder (and mod_configs\dirttown_casual.ini if you like).
  Rocks you broke or destroyed and loads you laid stay that way in your save, as the game made them.

License: MIT. Includes Dear ImGui (MIT) and the Mod Loader SDK (MIT): THIRD-PARTY-NOTICES.txt.
