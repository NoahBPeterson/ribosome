# Flora editor package

Ribosome builds the package Spore's unreleased plant editor (config 0x1c7eca95) needs on the player's machine, from
the game's own packages, the first time the game starts with the flora-editor mod installed
(`src/flora/flora_build.cpp`, into `ribosome/cache/flora.package`; built again when the game's packages or the
build change). Nothing of the game's ships with Ribosome. The package holds:

- a model for each of the editor's parts (group 40666000). Maxis shipped none. 52 parts are cut from the plants
  Maxis baked (`extract.py`), with flat leaves cut to their texture's outline (`cutout.py`) and their shading
  made from the part's paint-region map (`shade.py`). The rest are made or borrowed (`gen.py`). Each model is
  rebuilt around a creature part's (`../rig/rw4.py`, picking tree included).
- a start plant of each size (40666200!f10a0001 small, f10a0005 medium, f10a0006 large) the editor can load, and
  their name records.
- the editor's setup with existing skin effects, and the skin-paint effects the plant themes and Maxis's plants name, made from the creature ones.
- the galaxy screen's Create menu with Small, Medium and Large Plant buttons (`mkbutton.py`, through `spui.py`, the
  .spui reader and writer). The mod's `editor.createButton` handles their clicks.
- the Sporepedia's lists of your own, editable and downloaded creations, with the game's own plant filter in them
  (Galactic Adventures' versions when it's installed).

The Python scripts here are where the build was worked out, and stay its reference: `mkpkg.py` builds the same
package into `work/flora/`, and `compare.py` compares it with the C++ build's, resource by resource. The two agree
byte for byte except the part textures (a different blur and resize: at most 2 of 255 apart). The C++ build on its
own, outside the game:

    c++ -std=c++17 -O2 -Isrc/flora src/flora/flora_build.cpp tools/flora/flora_build_main.cpp -o build/flora-build
    build/flora-build "<Spore>/Data" out.package

Run it with a Python that has numpy and Pillow:

    python3 tools/flora/mkpkg.py

## Data

The scripts read their data from `work/flora/` (or `$FLORA_DATA`). It is extracted from the game, so it stays out
of git. `data.py <Spore's Data folder>` writes all of it but `parts.pkl` (`extract.py`) from the game's packages,
each change made by recipe:

| file | what |
| --- | --- |
| `floraparts.pkl` | the flora parts' property files (Spore_Content, 40666000) |
| `parts.pkl` | geometry cut from the baked plants (`extract.py`) |
| `lods.pkl` | the parts' textures (406a2100, .rw4) |
| `have.pkl` | model keys that exist in the game's packages |
| `paintpalette.pkl` | paint mode's tabs with pictures (`tabs/`, drawn by `draw_tabs.py`) and its swatch page, moved up |
| `effects.pkl` | the plant skin-paint effects that never shipped (497767b9, ea5118b1), from the creature ones |
| `filters.pkl` | the Sporepedia's filter lists that left plants out (cc489c6f), plants added |
| `setup.prop` | the editor's setup (40600100!1c7eca95), skin effects replaced, bounds raised |
| `camera.prop` | the editor's camera (40410100!ef076725), able to go further out |
| `start.438f6347`, `start.030bdee3` | the start plant and its name record |
| `t_6a6d84cc.rw4` | the creature part the models are built around (40606000!6a6d84cc) |
| `lay_52c07413.spui` | the galaxy screen's layout (40464200!52c07413) |

`orbs.py` finds the editor's joint orbs in a screenshot, for test drives.
