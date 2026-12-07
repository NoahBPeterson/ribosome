-- Lists every creation with a baked model and exports each to <ribosome>\exports\0x<id>.glb.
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
