-- Spore ships a plant editor ("Flora Editor Setup", config 0x1c7eca95) that nothing opens. This mod opens it from
-- three buttons in the galaxy screen's Create menu, a plant of each size (the menu's layout is in the package
-- Ribosome builds for it), and from Ctrl+Shift+F (a small plant).
--
-- A plant's size is where it grows on a planet and how big it is drawn there. Each button starts a plant of its
-- size; the editor's size list (bottom left) can still change it. Choosing the size first is an idea from Flora Editor
-- Reconstruction (https://github.com/A-xesey/Flora-Editor-Reconstruction, by A-xesey, 0KepOnline and Splitwirez);
-- none of its code or files are used here.
local SIZES = {
    -- title: one of Ribosome's words (lang/<locale>/ribosome.txt), shown while the pointer is on the button
    { button = 0xf10a0011, start = "40666200!f10a0001.438f6347", title = "editor.plant_small" },
    { button = 0xf10a0012, start = "40666200!f10a0005.438f6347", title = "editor.plant_medium" },
    { button = 0xf10a0013, start = "40666200!f10a0006.438f6347", title = "editor.plant_large" },
}

local function open(start: string)
    if game.mode() == "editor" then
        print("flora editor: close this editor first")
        return
    end
    local ok, why = editor.open("flora", start)
    print(if ok then "flora editor: opening" else `flora editor: {why}`)
end

editor.fixFloraPaint()   -- the plants' own paint path never shipped: paint them as creatures are
editor.fixPlantSizes()   -- the size list (small, medium, large): words for its rows, all three shown on opening
editor.fixPlantLimbs()   -- branches: drag the ball at a limb's end to bend it; click one for its length handles
editor.fixPlantSporepedia()  -- the Sporepedia's Edit and Delete for plants (the package lists them)
editor.namePlants()      -- the random-name button, with plant names
planets.replaceDeletedPlants() -- a planet whose plant was deleted grows one of the game's in its place
editor.checkPlantFruit() -- fruit: a count while building, and a warning on Save when creatures couldn't eat it
for _, size in SIZES do
    editor.createButton(size.button, function() open(size.start) end, size.title)
end
input.bind("Ctrl+Shift+F", function() open(SIZES[1].start) end)

-- A planet shows a plant only when its models were made before it loads: made at the main menu, in the background.
local function buildPlants()
    if game.mode() == "galaxy" then planets.buildPlants() end
    task.delay(5, buildPlants)
end
task.delay(10, buildPlants)
