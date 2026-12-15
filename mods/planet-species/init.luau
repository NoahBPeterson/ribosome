-- Planet Species: the Mods tab's two choices, passed to planets.populate. Applies to planets set up from now on.
local function apply()
    local plants = if settings.get("plants") == "Mine first" then "mine" else nil
    local creatures = if settings.get("creatures") == "Mine first" then "mine" else nil
    local fruit = if settings.get("fruit") == "Use them too" then "any" else "needed"
    planets.populate({ plants = plants, creatures = creatures, fruit = fruit })
    if plants or creatures then
        local mine = planets.mine()
        print(`your creations: {#mine.plants} plants, {#mine.creatures} creatures`)
    end
end

apply()
settings.on("changed", function()
    apply()
end)

-- A planet shows a plant only when its models were made before it loads: made at the main menu, in the background.
local function buildPlants()
    if game.mode() == "galaxy" then planets.buildPlants() end
    task.delay(5, buildPlants)
end
task.delay(10, buildPlants)
