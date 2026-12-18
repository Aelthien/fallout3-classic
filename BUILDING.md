# Building Fallout 3 Classic

This is the source of `isometric.dll`, the FOSE plugin in Fallout 3 Classic (Nexus Mods, Fallout 3,
mod 27873). The tag `v0.1.6` is the exact source of the 0.1.6 release.

## The plugin (isometric.dll)

You need Windows, Visual Studio 2022 or later with "Desktop development with C++" (0.1.6 was built
with Visual Studio 2026, MSVC 14.51) and CMake 3.20 or later.

1. Get FOSE 1.3 beta 2 (`fose_v1_3_b2.7z`, https://fose.silverlock.org/). Copy its `src` folder to
   `extern/fose_src`, so that `extern/fose_src/fose/fose/GameAPI.cpp` exists. FOSE's source is not
   ours to publish, so it is not in this repository; the plugin builds against it unchanged.
2. From the repository's root:

   ```
   cmake -S plugin -B plugin/build -A Win32
   cmake --build plugin/build --config Release
   ```

3. The plugin is `plugin/build/Release/isometric.dll` (32-bit, like the game). The build also runs
   two small self-tests of the turn and path logic (`turns_test`, `nav_test`) and stops if they fail.

Built this way from `v0.1.6`, the DLL is the released one's size (577,536 bytes) and differs from it
only in 57 bytes of build timestamps and debug information.

## The rest of the release archive

- `Isometric.esp`: `python tools/build_esp.py "<Fallout 3 folder>"` writes `esp_build/Isometric.esp`
  from records in the game's `Fallout3.esm` (Python 3, standard library only).
- The HUD files: extract the game's menus once with
  `python tools/bsa_extract.py "<Fallout 3 folder>/Data/Fallout - Misc.bsa" extern/menus_vanilla "menus\\"`,
  then `python tools/build_menus.py` writes `menus_build/` (the edited HUD file and the mod's pictures).
- `tools/deploy.ps1` builds all of it and installs it into a Fallout 3 folder; `tools/package.ps1`
  makes the release zips from what it built.

## What the plugin does

FOSE loads it into Fallout3.exe (version 1.7.0.3). It changes the running game in memory only:
call and jump patches at fixed addresses of that exe (camera, input, HUD, menus, combat), written
with `VirtualProtect`, and console commands run through FOSE. It reads its settings from
`Data\FOSE\Plugins\isometric.ini` and writes its log to `isometric.log` in the game folder. With the
optional `ClassicMusic` setting it copies another mod's music files (if the player put them in
`Data\FOSE\Plugins\isometric_skins`) into `Data`, moving the game's own aside, and puts them back
when the setting is turned off; it only ever removes the copies it listed in its own record files
(`plugin/src/skin.cpp`). It makes no network connections and starts no other programs.

## Credits

Engine addresses and class layouts came from Fallout3-FLOW (MIT), ButcherPeteFOSE and
f3_decomp by momusdigital (CC0), and were checked against the game. Written with an AI coding
assistant (Claude).
