# GTA V Enhanced: cutscene pacing and minimap rotation fix

An ASI plugin for **Story Mode** in GTA V Enhanced (PC).

- **Cutscenes:** motion is unevenly paced because cutscene time follows the audio position, which only advances in blocks. The plugin advances it by the frame step and gently pulls it towards the audio.
- **Minimap:** the map moves in steps during slow camera turns because its heading is kept in whole degrees. The plugin keeps the fraction.

## Install

1. You need an ASI loader that works with GTA V Enhanced, such as the one that comes with Script Hook V.
2. Download `GTAVEnhanced.CutsceneFix.asi` from Releases and put it next to `GTA5_Enhanced.exe`.
3. Turn BattlEye off and start Story Mode.

`GTAVEnhanced.CutsceneFix.log`, next to the plugin (or in `%TEMP%`), should say:

    Cutscene clock installed.
    Minimap fix installed.

**Do not use this in GTA Online.** Remove the loader and the plugin, and turn BattlEye back on, before going online.

## Status

Tested by one player, on one PC. A game update can break it; if the code it expects is not found, it logs that. To uninstall, delete the `.asi`.

## Build

Run `./build.sh` with MinGW-w64.

## Credits and licence

Both fixes are ports of work in [ThirteenAG's WidescreenFixesPack](https://github.com/ThirteenAG/WidescreenFixesPack) (`GTAV.FusionFix`, for the Legacy edition). The Enhanced port was written with Claude, an AI model by Anthropic. Licensed under GPL-3.0.

Not affiliated with or endorsed by Rockstar Games or ThirteenAG.
