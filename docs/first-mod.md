# Your first mod

This page takes you from the Ribosome release zip to a mod of your own that runs in the game. It takes about
fifteen minutes. You need Spore (the 2024 PC release, Steam or GOG) and a text editor.

## 1. Install Ribosome

1. Find the game's folder:
   - **Spore:** the folder with `SporeApp.exe` in it, `SporeBin`. On Steam, right-click Spore → Manage →
     Browse local files, then open `SporeBin`.
   - **Galactic Adventures:** `SporebinEP1`. On Steam it is a separate game with its own folder: right-click
     Galactic Adventures (not Spore) → Manage → Browse local files, then open `SporebinEP1`. On GOG it is
     beside `SporeBin`.
2. Unzip the release into that folder. Next to `SporeApp.exe` you now have `version.dll` and a `ribosome`
   folder:

   ```
   SporeBin/
     SporeApp.exe        (the game's own)
     version.dll         (loads Ribosome)
     ribosome/
       ribosome.dll      (the extender)
       mods/hello/       (an example mod)
       plugins/          (native plugins; graphics.dll is the graphics settings)
       types/            (ribosome.d.luau, for your editor)
       tools/            (ribosome-check.exe)
   ```

3. Start the game as usual. On a Mac or Linux (Wine, CrossOver, Proton), first tell Wine to load
   `version.dll` from the game's folder: see "Wine, CrossOver and Proton" in [`install.md`](install.md).

Ribosome changes no game files. To uninstall it, delete `version.dll` and `ribosome`.

## 2. Check that it runs

Quit the game once it shows the galaxy screen, and open `ribosome/ribosome.log`. Near the top:

```
Ribosome 0.1.3 starting
game: Spore (Steam), build spore-2024, sha256 ...
functions: 21878 named functions for spore-2024
...
mods: 1 to load: ribosome.hello 1.0.0
[hello/init.luau] Hello from Luau, Ribosome 0.1.3
```

The last line comes from `mods/hello/init.luau`. Every line a mod prints goes to this log, after its
folder's name. The log is rewritten each time the game starts, and the previous one is kept as
`ribosome.log.1`.

If there is no `ribosome.log`, Ribosome didn't load: check that `version.dll` is next to `SporeApp.exe` (not
inside `ribosome`), and on Wine that the override is set.

## 3. Make your own mod

A mod is a folder in `ribosome/mods/` with two files:

- `mod.luau`, the manifest: the mod's id, name and version, and its options.
- `init.luau`, the mod's code. It runs once when the mod loads, and sets up what should happen later (event
  handlers, hotkeys, tasks).

Copy `mods/hello` to `mods/first-mod`, and replace `mod.luau` with this. Change `you` to your own name: the id
is yours, a dot, then the mod's name.

```lua
local mod: RibosomeManifest = {
    id = "you.first-mod",
    name = "First Mod",
    version = "1.0.0",
    description = "Says which stage you are in.",
}
return mod
```

Replace `init.luau` with this:

```lua
-- Each time the stage changes, write it to the log.
game.on("stageChanged", function(e)
    print(`stage: {e.previous or "none"} -> {e.stage or "none"}`)
end)

-- F9: the stage now, as a message on screen.
input.bind("F9", function()
    local stage = game.stage()
    ui.message(if stage then `You are in the {stage} stage` else "You are not in a game")
end)

print("first-mod is ready")
```

Start the game. The log has `[first-mod/init.luau] first-mod is ready`. Start or load a game: the log gets
`[first-mod/init.luau] stage: none -> creature` (or whichever stage it is), and once you can play, F9 shows
"You are in the creature stage" at the bottom left of the screen. The stage event, the message and the hotkey
are three parts of the script API; [`api.md`](api.md) lists all of it.

## 4. When something is wrong

Mistakes go to the log with their file and line. An error while `init.luau` runs stops it there:

```
[first-mod/init.luau] error: first-mod/init.luau:9: attempt to call a nil value
```

An error in a handler ends that call; the line names the event, and the handler runs again next time:

```
[game.stageChanged] error: first-mod/init.luau:5: attempt to call a nil value
```

If a Ribosome function crashes inside the game's code (or a plugin's), that call fails with an error like any other,
and `pcall` catches it. The game keeps running, but it may be unsteady afterwards, and the log says so:

```
error: my-mod/init.luau:21: bakeEditing crashed: access violation reading 0x00000000 at SporeApp.exe+0x1234
```

A mistake in `mod.luau` keeps the mod from loading, and the log lists each one:

```
mods: first-mod/mod.luau:2: `id` must be your name and the mod's, joined by a dot, in lowercase letters, digits and hyphens, like "noah.better-combat"; got "First Mod"
mods: first-mod not loaded: its manifest has 1 error(s)
```

Other mods keep running either way, and so does the game. Both kinds are easier to catch before the game
starts: see step 6.

## 5. Change it while the game runs

You don't need to restart the game to try a change to `init.luau`:

1. Save the file.
2. Open the game's settings, then the **Mods** tab: in a game, Escape → Settings; on the galaxy screen, the
   Spore button at the bottom left → Settings.
3. Turn your mod **Off**, then **On**. Turning it off removes its handlers, hotkeys and tasks; turning it on
   runs `init.luau` again, read from the disk.

The Mods tab is also where players turn mods off, change their options and rebind their hotkeys (F9 here).
Changes to `mod.luau`, and new mod folders, need a restart of the game.

## 6. Check your code before you run it

The API is described as Luau types in `ribosome/types/ribosome.d.luau`, so a checker can catch a misspelled
function or a wrong argument before the game sees it.

- **In your editor:** install [luau-lsp](https://github.com/JohnnyMorganz/luau-lsp) (in VS Code: the "Luau
  Language Server" extension). In its settings, set the platform to "standard" (`luau-lsp.platform.type`), and
  add the full path of `ribosome.d.luau` to `luau-lsp.types.definitionFiles`. Open your mod's folder: you get
  completion, the description of each function, and errors as you type.
- **From the command line:**

  ```
  ribosome\tools\ribosome-check.exe ribosome\types\ribosome.d.luau ribosome\mods\first-mod\mod.luau ribosome\mods\first-mod\init.luau
  ```

  It prints `no problems`, or each problem with its file and line. It runs Luau's type checker and the same
  checks on the manifest that the game runs.

## Where to go next

- [`api.md`](api.md): everything a script can use (events, the game's objects, messages, hotkeys, storage,
  settings).
- [`manifest.md`](manifest.md): every field of `mod.luau`, including options players change in the Mods tab
  and how mods depend on each other.
- [`design.md`](design.md): native plugins, for what scripts can't do yet.
