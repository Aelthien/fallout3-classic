# Fallout New Vegas Classic

Version 0.1.6.7, experimental, for New Vegas and for Tale of Two Wastelands.
Plays Fallout: New Vegas the way Fallout 1 and 2 played: a fixed top-down view at their own angle,
turn-based fights with action points, and the game's own interface. It is the same mod as Fallout 3
Classic, built for New Vegas.

**What has been tried in New Vegas:** Goodsprings and the road out of it. The top-down camera indoors
and out, walking by mouse (across cell borders, into and out of houses), the bottom bar, the minimap
and quest tracker, the flat Pip-Boy with its page buttons, travel from the world map, a turn-based
fight with aimed shots, a creature fleeing and the fight ending, dialogue and a talking head (Doc
Mitchell). **Not tried yet:** a new game played from the start, the Strip and the other big places,
companions and their wheel, hardcore mode, the casino games and the add-ons (Dead Money, Honest Hearts,
Old World Blues, Lonesome Road). **Tale of Two Wastelands:** tried in Megaton and Springvale (camera,
roof cut, bar, minimap); a new game from Vault 101 not tried yet. Keep a save from before you install it.

## What's new in 0.1.6.7

- Fixed: after about two minutes without a key press, the bar's INV, CHA and MAP buttons and the
  Pip-Boy keys did nothing until you walked.
- Fixed: a crash in New Vegas's own path finding when the game ran short of memory, for example on
  entering a house with many mods and no 4GB patch. The 4GB patcher is still recommended.

## What's new in 0.1.6.6

- Fixed: the lists of the Pip-Boy answered the mouse only in their left part. The whole row does now.
- Fixed: the page for a weapon's mods was not drawn, so you could not fit a mod in the top-down view.
- Fixed: the repair page sat in the corner over a black panel. It is in the middle now, like the others.
- Fixed: the bottom bar stayed on screen over the casino games, crafting and the choice of traits. It is
  hidden while one of them is open.

## What's new in 0.1.6.5

- Fixed: moving the mouse turned your character on the spot in the top-down view (LeeborTheHermit's
  report). The mouse only points there now; in first person it looks around as before.

## What's new in 0.1.6.4

- Fixed: attacks did nothing with **JIP LN NVSE** installed, so nobody could fight in Tale of Two
  Wastelands, which needs it. JIP LN changes the command the mod used to press Attack.
- Fixed: the help the game shows the first time you open a Pip-Boy page was not drawn, and Tab did not
  close the Pip-Boy until you pressed E. It shows now, with its Close button.
- Fixed: **F** (first person) sometimes left the camera behind your character instead.
- **F8** during the opening now says that the view comes on by itself when the opening is over, and no
  longer leaves the view off afterwards.

## You need

- Fallout: New Vegas for PC, version **1.4.0.525** (the Steam and GOG releases).
- **xNVSE** 6.4 or newer, from https://github.com/xNVSE/NVSE/releases. Start the game with
  `nvse_loader.exe` (or with the 4GB patcher, which starts xNVSE by itself).
- **Recommended for stability:** the **4GB patcher** (Nexus Mods, New Vegas, mod 62552) and a heap
  replacer or **NVTF (New Vegas Tick Fix)**. Unpatched New Vegas can crash in its own memory allocator
  when loading busy interiors, with or without this mod.
- For Tale of Two Wastelands, only what TTW itself needs: its own NVSE plugins (TTW NVSE plugin,
  JIP LN, JohnnyGuitar, lStewieAl's Tweaks, ShowOff), the 4GB patch and `bBackgroundLoadLipFiles=1` in
  `FalloutCustom.ini`. TTW names any that are missing in a message box when a save loads.

## Install

1. Copy this archive's `Data` folder over the game's `Data` folder (or install it with your mod manager).
2. Add the line `Isometric.esp` to `%LOCALAPPDATA%\FalloutNV\plugins.txt`, or tick it in your mod manager.
3. Start the game with xNVSE and load a save.

It puts two menu files in `Data\menus`: the HUD (`menus\main\hud_main_menu.xml`) and the Pip-Boy's
page buttons (`menus\isometric\pip_tabs.xml`). An interface mod that replaces the HUD file (Vanilla UI
Plus, DarNified UI, or one installed through UIO) will not work together with it; not tried yet.

The optional Fallout 1-style interface and the optional isometric camera are archives of their own:
install them after this one.

### Nothing happens in game (the normal camera, F8 does nothing)

Then the plugin did not load. The game also says so in a message box ("Fallout New Vegas Classic is
not running") a few seconds after a save loads. Check, in this order:

1. The game was started with xNVSE (Steam's Play button starts it without, unless the 4GB patcher is
   installed).
2. `Data\NVSE\Plugins\isometric_nv.dll` is really in the game folder.
3. Open `nvse.log` in the game folder. It should have a line ending
   `isometric_nv.dll (isometric; version 1; infoVersion 1) loaded correctly`.
4. Please include `nvse.log` with your report. Only Debug builds produce `isometric.log`.

## How it differs from Fallout 3

- The opening at Doc Mitchell's house plays as it always did; the mode comes on by itself when its quest,
  "Ain't That a Kick in the Head", is over.
- The bar, the minimap and the quest tracker take the HUD colour you set in the game's options.
- Talking heads: the characters with a voice of their own (Doc Mitchell, Benny, Boone, Cass, Veronica,
  Arcade, Caesar, Mr. House, Raul, Lily and the others). Sunny Smiles and others with a shared voice
  talk in the dialogue box.
- The Mod Configuration Menu page is Fallout 3's; in New Vegas the settings are in the ini only.
- Indoors, New Vegas's fake bounce light (glowing cards along the walls and light rays at the windows)
  is left out while the mode is on: with the ceiling cut away it showed as glowing lines on the walls.

## Controls

The same as in Fallout 3 Classic: left click to walk, use, talk and (in a fight) attack; right click
twice on someone to attack; right click in a fight for an aimed shot; Space or END TURN ends your turn;
the mouse wheel zooms slightly; Left and Right arrow turn the view a quarter; Alt highlights what you
can use; F switches to first person and back; N shows or hides the minimap; F8 turns the mode off and
on; Tab or INV / CHA / MAP open the Pip-Boy.

## Settings

See [Camera stabilization](CAMERA.md) for how Classic reduces camera bob and flicker.

`Data\NVSE\Plugins\isometric.ini`, the same file as Fallout 3's: each line is explained in it, and a
change saved while the game runs takes effect within a second. The keys are DirectInput scan codes
(F8 is 66). `ClassicMusic` has not been tried in New Vegas.

## Remove

Delete `isometric_nv.dll` and `isometric.ini` from `Data\NVSE\Plugins` (and `isometric_square.ini` if
you have the camera add-on), `Isometric.esp` from `Data`, the folder `Data\textures\interface\isometric`,
`Data\menus\main\hud_main_menu.xml` and the folder `Data\menus\isometric`. Take the line `Isometric.esp`
out of `plugins.txt`.

## Credits

- The xNVSE team: the script extender this plugin is written for.
- The FOSE team, Fallout3-FLOW (MIT), ButcherPeteFOSE and f3_decomp by momusdigital (CC0): the Fallout 3
  build this one comes from.
- Written with an AI coding assistant (Claude).

Fallout is a trademark of its owner. This mod is not affiliated with or endorsed by them, contains
no game executable, and needs your own copy of the game.

## Travel maps

Classic recognizes the worldspace editor ID ClassicOverworld and town IDs
starting with ClassicTown_. Use ClassicSection_ for playable areas with
a 1000-unit camera width. Existing travel maps keep their original IDs.
The plugin detects these worlds without requiring a specific master or bridge
configuration. The overhead renderer still supplies the scene and marker graphics.

The travel panel uses named map markers in the persistent cell. Set
EnterRadius under [Travel] in isometric.ini to change the entry prompt
distance (default 384). Move any custom value from the previous section.
Rebuild the New Vegas menus and install them alongside the updated DLL.
