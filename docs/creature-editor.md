# The creature editor: where to hook it

A triage of the creature editor's code in the [Spore decompilation](https://github.com/NoahBPeterson/spore-decomp),
for planning Ribosome's editor events and handles. Figures are from the decompilation on 2026-11-27.

## Summary

Most of the editor already has C++ source in the decompilation. What's missing is **names**: most of its functions
are placed on retail addresses under made-up stand-in names (`cSPEditorBlock_s0043_bbc0`), not their real ones.
The developers' 2008 debug build lists every class and method, so the real names exist; the missing step is
pairing each retail function with its function in that build. The second gap is **class layouts**: headers for the
main classes exist, generated from the debug build with sizes adjusted for retail, but they aren't verified against
the shipped game yet.

## Where the code is

| Folder | Functions | Size | Byte-exact (by bytes) | Has C++ source | Real names |
|---|---:|---:|---:|---:|---:|
| `SPEditors/`: editor shell, UI, palettes, test drive, abilities | 5,170 | 1.2 MB | 30% | 73% | 1,532 |
| `SPBake/`: parts, model, budget, validity, paint, baking, species | 1,940 | 0.9 MB | 34% | 87% | 436 |
| `SPCreatureAnim/`: animating the creature (walking, IK) | 1,227 | 0.4 MB | 16% | 83% | 183 |

Module assignments come from the decompilation's module map (`work/migrate/modmap.json`), which is about 90%
accurate. Some functions sit in the wrong module (six `cSPEditorManipulationLimb` methods are listed under
`SPCreatureAnim/gait_dynamics.obj`), so find hook targets by name, not by module.

## The classes a mod would target

"Dev methods" is how many methods the debug build lists. "Named" is how many are placed on retail addresses; all of
those are in `data/functions.tsv` with addresses for both Spore and Galactic Adventures. "Byte-exact" functions
have proven signatures and calling conventions; the others have readable source whose argument types still need
checking before a hook relies on them.

| What a mod does | Class | Dev methods | Named | Byte-exact |
|---|---|---:|---:|---:|
| Enter and leave the editor, input, save, undo | `SP::cAppModeEditorBase` | 197 | 59 | 26 |
| The creature being edited | `SP::cSPEditorModel` | 80 | 2 | 1 |
| A part: placement, symmetry, snapping | `SP::cSPEditorBlock` | 296 | 10 | 3 |
| Limbs and joints | `SP::cSPEditorLimbStructure`, `cSPEditorLimbJoint` | 89 | 0 | 0 |
| Spine | `SP::cSPEditorSpine` | 64 | 14 | 3 |
| Part and stat helpers | `SP::EditorUtils` | 269 | 41 | 23 |
| DNA budget and complexity limit | `SP::cSPEditorBudget`, `cSPEditorComplexityMeter` | 21 | 6 | 2 |
| Rules on what can be saved | `SP::cSPEditorModelValidity`, `EditorValidity` | 43 | 9 | 1 |
| Abilities and stats icons | `SP::cSPEditorVerbIcon`, `cSPEditorVerbIconTray`, `cSPEditorBlockAbilities` | 129 | 27 | 16 |
| Paint | `SP::cSPEditorPaintTheme`, `nSPSkinner::cPaintSystem` | 73 | 14 | 4 |
| Building the final mesh | `SP::cEditorBaker`, `nSPSkinner::cMesh` | 83 | 6 | 1 |
| Into the game | `SP::cSPEditorSpeciesManager`, `cSpeciesProfile` | 47 | 6 | 3 |
| Test drive | `SP::cSPPlayMode`, `cSPPlayMode_Creature` | 114 | 35 | 17 |
| Part list | `SP::cSPObjectTemplateDB`, palette UI classes | 160 | 31 | 23 |

## Hook points available now

All of these are named and have addresses in both builds:

- **Editor opened and closed:** `cAppModeEditorBase::Activate` and `Deactivate` (vtable slots 6 and 7), `Init`,
  `SetMode`, `PrepareAppForNewModel`.
- **Part picked from the palette:** `cAppModeEditorBase::PurchaseBlock` (byte-exact); its only caller is
  `HandlePaletteItemTriggerMessage`. (`SetSoundBlockAdded` and `SetSoundBlockRemoved` are not add and remove hooks:
  their only caller is `HandleAnimatedEvent`, the sounds of animation events.) Every add and removal goes through
  `cSPEditorModel`, which isn't named yet.
- **Save and load:** `cAppModeEditorBase::SaveModel`, `LoadModel`, `GetEditorSaveability` (byte-exact), and
  `cSPEditorModel::LoadBlocks` (byte-exact).
- **Limits:** `cSPEditorBudget::Update`, `cSPEditorModelValidity::TestSize`, `TestLimbs`, `TestScales`.
- **Undo and redo:** `cAppModeEditorBase::Undo`, and `Redo` (byte-exact).
- **Test drive:** `cSPPlayMode::Init`, `Update`, `Stop`.

## Plan and status

1. **Place the debug build's names on the editor's retail functions** (decompilation side): spore-decomp PR #682.
   A new matcher phase pairs functions inside one object of the module map (order differs between the builds, so
   it pairs by matched callers and callees, shared tokens and size). It adds 3,942 names game-wide, 99.2% correct
   on a hold-out test. After it merges, rerun `tools/gen_addresses.py`. Editor classes gain the most:

   | Class | Named before | After |
   |---|---:|---:|
   | `cSPEditorBlock` | 10 | 41 |
   | `cAppModeEditorBase` | 56 | 90 |
   | `EditorUtils` | 30 | 61 |
   | `cSPPlayMode` | 33 | 54 |
   | `cSPEditorSpine` | 14 | 31 |

   Still unnamed: `cSPEditorModel` (2 of 80), the limb classes (0 of 89) and `nSPSkinner::cMesh` (0 of 40).
   Their objects have no anchors, so the module map can't place their functions. A folder-wide search was only
   81% correct and wasn't applied.
2. **Verify the layouts** (decompilation side): spore-decomp PR #683, `tools/migrate/layout_evidence.py`, checks a
   header against byte-exact methods of the class. **`cAppModeEditorBase.h` is wrong after 0x150**: retail adds
   fields, so do not read members past 0x150 at the header's offsets. Proven retail offsets so far:

   | Member | Retail offset | Header says |
   |---|---|---|
   | `mUndoLocalStateList`, `mUndoList` (vectors) | 0x160, 0x174 | 0x158, 0x16c |
   | `mUndosLeft` | 0x188 | 0x180 |
   | `mTutorialPartMode`, `mTutorialPlayMode`, `mTutorialPaintMode` | 0x214, 0x218, 0x21c | 0x20c, 0x210, 0x214 |
   | `mEditorMode` (part, paint or play) | 0x31c | 0x2d0 |

   Members up to 0x150 that byte-exact code confirms: `mCurrentMouseDown` 0x30, `mDevUI` 0x78,
   `mLightingWorld` 0x7c, `mEditorSaveModel` 0x98, `mSaveSkinManager` 0x14c, `mSaveLoadFactory` 0x150. The header
   fix is a follow-up in `tools/migrate/layout_overrides.json`.
3. **Editor events** (Ribosome side), built, not yet seen in the game: `editor.on("enter")`, `editor.on("leave")`
   and `editor.on("partFromPalette")` (`src/core/editor.cpp`, `examples/editor-test`). Each says which editor
   (`config`, from `SP::Editor::eEditorConfig`) and its mode (parts, paint or play). They read only the fields that
   byte-exact code proves: editor +0x1cc launch data, launch data +0xc the config (`SetCurrentConfig`), editor
   +0x31c the mode (`ShowTutorial`). They have their own `editor.on` instead of `ribosome.on` because Luau's checker
   can't infer a handler's argument through an overloaded `ribosome.on`. Still to do: parts added other ways and
   removed, saving, and validity (`cSPEditorModel`, `SaveModel`, `cSPEditorModelValidity`), and handles to the
   creature and its parts, which wait for step 2.
