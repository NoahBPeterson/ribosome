-- Ctrl+Shift+E: save a creation as a glTF model (.glb) in <Documents>\My Spore Creations\Exports. In an editor, what the editor shows now,
-- unsaved changes included (baked as a temporary copy: the creation itself isn't touched); anywhere else, the
-- player's creature. Each file's name has the date and time, so nothing is overwritten.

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
