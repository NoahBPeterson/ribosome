# Installing Ribosome

Supported games: the 2024 PC release of Spore and Galactic Adventures, from Steam or GOG
(`SporeBin/SporeApp.exe` and `SporebinEP1/SporeApp.exe`).

## Where it goes

Unzip the release into the folder with the `SporeApp.exe` you play: `version.dll` goes next to the game, and
`ribosome/` beside it. Each game needs its own copy:

- **Spore:** `SporeBin`.
- **Galactic Adventures on Steam:** Steam installs it as a separate game, with its own full copy of Spore, in
  `steamapps/common/spore 24720/SporebinEP1` (right-click Galactic Adventures in the library → Manage → Browse
  local files). Installing into Spore's own folder does nothing for Galactic Adventures.
- **Galactic Adventures on GOG:** `SporebinEP1`, beside `SporeBin`.

Start the game as usual; `ribosome/ribosome.log` says what loaded. Ribosome changes no game files: delete
`version.dll` and `ribosome/` to uninstall it.

## What's in the folder

| Where | What | How to turn it off |
| --- | --- | --- |
| `ribosome.dll`, `../version.dll` | Ribosome itself (`version.dll` only loads it) | delete both |
| `plugins/graphics.dll` | the [graphics settings](graphics.md) | Mods tab: "Plugin graphics.dll" (from the next start), or `[plugins] graphics=0` |
| `mods/exporter/` | Ctrl+Shift+E saves a creation as a 3D model | Mods tab, or delete the folder |
| `mods/flora-editor/` | the plant buttons in the Create menu | Mods tab, or delete the folder |
| `mods/planet-species/` | puts your own plants and creatures on creature-stage planets ("Mine first" on the Mods tab; off by default) | its two choices on the Mods tab, or delete the folder |
| `mods/hello/` | an example mod for modders: two lines in `ribosome.log` | Mods tab, or delete the folder |
| `lang/` | the words on the options screen, in the game's 22 languages | |
| `ribosome.ini` | the settings, written with the defaults at the first start, each with a note | |
| `ribosome.log` | what loaded and what happened, for bug reports | |

## Wine, CrossOver and Proton

**Load Ribosome's `version.dll`.** Wine prefers its own built-in one. Tell it to load the one in the game folder:
`WINEDLLOVERRIDES="version=n,b"`. CrossOver ignores that variable: use Wine configuration → Libraries → add
`version`, set to "native, then builtin", or for Spore alone, from a terminal:
`wine --bottle <bottle> reg add 'HKCU\Software\Wine\AppDefaults\SporeApp.exe\DllOverrides' /v version /d native,builtin /f`.

**Steam.** The Steam executables need the Steam client running and signed in, in the same bottle or prefix.

**Retina screens.** On a Mac, Wine gives the game half the screen's pixels and macOS stretches them, so the game
looks soft. Turn on CrossOver's High Resolution Mode for the bottle (the bottle's settings, or
`wine --bottle <bottle> reg add 'HKCU\Software\Wine\Mac Driver' /v RetinaMode /d y /f`), then quit Steam and
everything else in the bottle and start it again: the desktop's size is only set when the bottle starts. Ribosome
then draws the windowed game with every pixel of the screen and its menus at their usual size. Setting the
bottle's DPI to 192 as well (`HKCU\Control Panel\Desktop`, `LogPixels`) keeps Steam and other programs at their
usual size. Without Ribosome, High Resolution Mode makes Spore's window half its size.

**"Could not find the Data directory [1004]".** Unmodded Spore often stops at start with this under Wine: the
game reads its registry strings with a length bug that Windows happens to survive. Ribosome fixes it as it loads,
so with Ribosome installed the error is gone.

**Galactic Adventures without its adventures.** If the Create menu has no Create Adventure and the galaxy has no
Captain Outfitter, the game runs without the expansion's data: Steam didn't write the expansion's registry key
in the bottle or prefix (seen under CrossOver, which had only `SPORE`). Add it as Steam's
`EP1InstallScript.vdf` would, with `DataDir` pointing at the game's `DataEP1` folder:

```
wine --bottle <bottle> reg add 'HKLM\SOFTWARE\Electronic Arts\SPORE_EP1' /v AddOnID /t REG_DWORD /d 2 /f /reg:32
wine --bottle <bottle> reg add 'HKLM\SOFTWARE\Electronic Arts\SPORE_EP1' /v PackID /t REG_DWORD /d 0x07a7f786 /f /reg:32
wine --bottle <bottle> reg add 'HKLM\SOFTWARE\Electronic Arts\SPORE_EP1' /v DataDir /d 'C:\Program Files (x86)\Steam\steamapps\common\spore 24720\DataEP1\\' /f /reg:32
```

(The last `\\` keeps the closing quote from being escaped.) Without it, scripts can't play the expansion's effects
either: `effects.play` says the game has no rainfall.

Tested: Spore and Galactic Adventures (Steam) under CrossOver 26.3 on macOS, Galactic Adventures (GOG) on
Windows 11, and Spore (GOG) under Wine 11.16 on macOS.
