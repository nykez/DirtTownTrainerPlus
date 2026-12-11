TRAINER PLUS for Dirt Town
https://github.com/nykez/DirtTownTrainerPlus

Extra tools for Dirt Town, on a paper sheet in the game's own look. F11 in a site opens it.

  Break rocks   every broken rock around you (blasted, broken off or dug out) is hit by the game's own
                rock shot, the one the crusher's jaw fires, and breaks into smaller pieces. Press again
                to break them smaller still. Optionally rocks still in the ground too.
  Fill a bed    pick a material (gravel, sand, dirt, topsoil, ore ...) and an amount: the hauler you
                drive, or a hook truck's tipper box, is filled with it the game's own way.

WHAT YOU NEED
  - Dirt Town 0.2.0, game build 5c25db8fe242 (the Steam public and staging branches, December 2026),
    or the older 0.1.0 build 9b728dc85f75. The build is on the main menu and on line 2 of
    Dirt Town\mods\modloader.log. On any other build the mod stays off and tells you so; it changes
    nothing.
  - The Dirt Town Mod Loader (version.dll next to dirttown.exe), tested with 2.4.0:
    https://github.com/veilednet/DirtTownModLoader
  - Windows 10 or 11, 64-bit. Nothing else to install.
  The Dirt Town Trainer is not needed. Both run side by side.

INSTALL
  1. Install the Mod Loader first, if you have not (its own download).
  2. In Steam: right-click Dirt Town > Manage > Browse local files. That is the folder with
     dirttown.exe in it.
  3. Drag the "mods" folder from this zip into that folder (or drop the whole zip into its mods
     folder: the loader reads zips too). You should end up with
         Dirt Town\mods\trainer_plus\trainer_plus.dll
         Dirt Town\mods\trainer_plus\mod.toml
  4. Start the game and load a site. Press F11.

USE
  F11            open or close the sheet (the mouse is the sheet's while it is open)
  Break rocks    set the radius and how many rocks at most, then "Break them". "Also in the ground"
                 includes rocks still bedded in the ground.
  Fill a bed     sit in a hauler, or in a hook truck carrying a tipper box (or stand next to one),
                 pick a material and an amount, then "Fill with ...". The game stops at a full bed.
  A button that cannot be used says why, in red, under it.

SETTINGS
  Dirt Town\mod_configs\trainer_plus.ini, written by the loader the first time the mod loads. Open it
  in Notepad, change what is after the = sign and save: the game picks it up within a second.
    menu = F11                       the key that opens the sheet
    break rocks = none               a key that breaks the rocks around you without the sheet
    fill bed = none                  a key that fills the bed without the sheet
    radius, max rocks, include rocks in the ground, fill material, fill m3   what the sheet last used
  Keys are written like F11, Numpad1, Ctrl+B, PageUp, "none" for no key. The numpad keys are free;
  most letters are already used by the game.

MULTIPLAYER
  Built for singleplayer: it probably doesn't work 100% in multiplayer. Use it there at your own risk.
  As a guest in someone else's game nothing is changed (the host decides). As the host, Break rocks
  works (the game sends its rock shots to the other players); Fill a bed is off in any game with
  other players, because nothing says that fill reaches their games.

IF SOMETHING IS WRONG
  Dirt Town\mods\modloader.log: lines starting with "trainer_plus:" say what it found and did.
  Please attach that file (and %APPDATA%\Dirt Town\dirttown.log) to a GitHub issue.

UNINSTALL
  Delete the Dirt Town\mods\trainer_plus folder (and mod_configs\trainer_plus.ini if you like).
  Rocks you broke and loads you laid stay in your save, as the game made them.

License: MIT. Includes Dear ImGui (MIT) and the Mod Loader SDK (MIT): THIRD-PARTY-NOTICES.txt.
