-- Exporter: Ctrl+Shift+E saves a creation as a glTF 2.0 model (.glb, for Blender and other 3D programs) in
-- <Documents>\My Spore Creations\Exports, named with the date and time, so nothing is overwritten.
--
-- Where to press it:
--   - In the creature or plant editor, opened from the galaxy screen's Create menu or from a game (spaceships don't
--     export yet, and buildings and vehicles are untested: issue #18). It exports what the editor shows at that moment, unsaved changes included: the
--     game bakes a temporary copy (a few seconds), and the creation itself isn't touched. Files: editor-<date>.glb.
--   - In a game, outside an editor (creature stage onward): it exports the player's creature, as the game last
--     baked it. Files: creature-<date>.glb.
--   - Anywhere else (the galaxy screen with no game open): nothing is exported, and the notice says why.
-- A notice at the bottom left of the screen gives the file's name, or why nothing was exported; ribosome.log has
-- the full path.

local function tell(text: string)
    print(`exporter: {text}`)
    ui.message(text, 10)
end

local function stamp(): string
    return os.date("%Y%m%d-%H%M%S")
end

local function export()
    local id: number?, name: string
    if game.mode() == "editor" then
        local copy, why = creations.bakeEditing()
        if not copy then
            tell(`Not exported: {why}`)
            return
        end
        tell("Exporting...")
        while creations.baking(copy) do
            task.wait(0.25)
        end
        id, name = copy, `editor-{stamp()}`
    else
        id = creations.player()
        if not id then
            tell("Not exported: open an editor, or play a game")
            return
        end
        name = `creature-{stamp()}`
    end
    local path, why = creations.export(id :: number, name)
    tell(if path then `Exported {name}.glb` else `Not exported: {why}`)
    if path then
        print(`exporter: {path}`)
    end
end

input.bind("Ctrl+Shift+E", export)
