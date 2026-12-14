-- Spore ships a plant editor ("Flora Editor Setup", config 0x1c7eca95) that nothing opens. This mod opens it from a
-- seventh button in the galaxy screen's Create menu (its layout is in packages/flora.package) and from Ctrl+Shift+F.
local START = "40666200!f10a0001.438f6347"  -- a new plant: the root, a stalk and a cap (this mod's package)
local BUTTON = 0xf10a0010                   -- the Create menu's Flora button

local function open()
    if game.mode() == "editor" then
        print("flora editor: close this editor first")
        return
    end
    local ok, why = editor.open("flora", START)
    print(if ok then "flora editor: opening" else `flora editor: {why}`)
end

editor.fixFloraPaint()   -- the plants' own paint path never shipped: paint them as creatures are
editor.fixPlantSizes()   -- the size list (small, medium, large): words for its rows, all three shown on opening
editor.createButton(BUTTON, open)
input.bind("Ctrl+Shift+F", open)
