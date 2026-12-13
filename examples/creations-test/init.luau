-- Lists every creation with a baked model and exports each to <Documents>\My Spore Creations\Exports\0x<id>.glb.
local function exportAll()
    local ids = creations.list()
    print(`creations-test: {#ids} baked creations`)
    local done = 0
    for _, id in ids do
        local path, why = creations.export(id)
        if path then
            done += 1
            print(`creations-test: {string.format("0x%08x", id)} -> {path}`)
        else
            print(`creations-test: {string.format("0x%08x", id)} not exported: {why}`)
        end
    end
    print(`creations-test: done, {done} of {#ids} exported`)
end

input.bind("F10", exportAll)

-- F12 in an editor: bake what it shows now (unsaved edits too) and export it as editor-0x<id>.glb.
input.bind("F12", function()
    local id = creations.editing()
    local copy, why = creations.bakeEditing()
    if not copy then
        print(`creations-test: the editor's creation not baked: {why}`)
        return
    end
    local waited = 0
    while creations.baking(copy) do
        task.wait(0.25)
        waited += 0.25
    end
    local path, failed = creations.export(copy, string.format("editor-0x%08x", id or copy))
    print(`creations-test: the editor's creation baked in about {waited} s: {path or failed}`)
end)

-- F11: just the player's creature.
input.bind("F11", function()
    local id = creations.player()
    if not id then
        print("creations-test: no player's creature (not in a game)")
        return
    end
    local path, why = creations.export(id)
    print(`creations-test: the player's creature {string.format("0x%08x", id)}: {path or why}`)
end)
