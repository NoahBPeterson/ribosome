# Flora editor package

`mkpkg.py` builds `mods/flora-editor/packages/flora.package`, the content Spore's unreleased plant editor (config
0x1c7eca95) needs to work:

- a model for each of the editor's parts (group 40666000). Maxis shipped none. 52 parts are cut from the plants
  Maxis baked (`extract.py`), with flat leaves cut to their texture's outline (`cutout.py`) and their shading
  made from the part's paint-region map (`shade.py`). The rest are made or borrowed (`gen.py`). Each model is
  rebuilt around a creature part's (`../rig/rw4.py`, picking tree included).
- a start plant (40666200!f10a0001) the editor can load, and its name record.
- the editor's setup with existing skin effects, and paint themes that point at existing skin effects.
- the galaxy screen's Create menu with a Plant button (`mkbutton.py`, through `spui.py`, the .spui reader and
  writer). The mod's `editor.createButton` handles its clicks.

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
| `themes.pkl` | the flora paint themes (406a0200), skin effects replaced |
| `setup.prop` | the editor's setup (40600100!1c7eca95), skin effects replaced, bounds raised |
| `start.438f6347`, `start.030bdee3` | the start plant and its name record |
| `t_6a6d84cc.rw4` | the creature part the models are built around (40606000!6a6d84cc) |
| `lay_52c07413.spui` | the galaxy screen's layout (40464200!52c07413) |

`orbs.py` finds the editor's joint orbs in a screenshot, for test drives.
