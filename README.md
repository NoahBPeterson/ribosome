# Ribosome

**A script extender for Spore.** Mods are [Luau](https://luau.org) scripts that run in a sandbox inside the
game. Ribosome loads from the game's folder and changes no game files: delete it and the game is back to normal.

Ribosome is an independent project. It is not affiliated with or endorsed by Electronic Arts, which owns Spore.
It is built with the help of AI tools.

Version 0.1, a developer preview: for modders who want to try it and say what they need next.
[`docs/ROADMAP.md`](docs/ROADMAP.md) lists what is planned and what is done.

## What you get

- **Flora editor:** Spore's unreleased plant editor, from Small, Medium and Large Plant buttons in the Create
  menu: branches, painting, saving, and your plants growing on planets.
- **Planet species:** your own plants and creatures on the planets the creature stage sets up ("Mine first" on
  the Mods tab).
- **Exporter:** Ctrl+Shift+E saves a creation as a 3D model (`.glb`, for Blender) in
  `Documents/My Spore Creations/Exports`. Spaceships don't export yet.
- **Graphics:** supersampling, FXAA, SMAA, sharpening, sharper baked creations, borderless full screen, and a
  sharp picture on high-resolution screens. See [`docs/graphics.md`](docs/graphics.md).
- **For modders:** scripts react to combat, the editors, the stage and hotkeys; read the world; show messages;
  keep saved data; and add options to a Mods tab in the game's settings. Native plugins cover what scripts
  can't do yet.

## Install

Unzip the release into the folder with the `SporeApp.exe` you play (`SporeBin`, or `SporebinEP1` for Galactic
Adventures) and start the game. [`docs/install.md`](docs/install.md) has the details: Galactic Adventures on
Steam, what's in the folder, and Wine, CrossOver and Proton (including Retina screens).

## Writing a mod

- [`docs/first-mod.md`](docs/first-mod.md): from the release zip to a mod of your own, step by step.
- [`docs/api.md`](docs/api.md): everything scripts can use. [`docs/manifest.md`](docs/manifest.md): the
  manifest, `mod.luau`.
- [`docs/design.md`](docs/design.md): scripts, native plugins and building Ribosome from source.
- [`docs/crashes.md`](docs/crashes.md): crash reports, and reading the game's own.

## License

MIT; see [`LICENSE`](LICENSE). Luau and SMAA are MIT as well, and MinHook is BSD 2-clause; a release has these
licenses in `ribosome/3rdPartyLicenses`.

The flora editor's fruit check, branch selection and Sporepedia fixes are adapted from the code of
[Flora Editor Reconstruction](https://github.com/A-xesey/Flora-Editor-Reconstruction) (MIT, Copyright (c) 2026
A-xesey), and some of its ideas come from there too. That mod is by A-xesey, Valla-chan, Splitwirez, 0KepOnline
and Delta Unit. Its license, what came from it, and everyone it credits are in
[`mods/flora-editor/LICENSE-FER`](mods/flora-editor/LICENSE-FER).
