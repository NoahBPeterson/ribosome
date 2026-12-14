-- Planet Species: the Mods tab's two choices, passed to planets.populate. Applies to planets set up from now on.
local function apply()
    local plants = if settings.get("plants") == "Mine first" then "mine" else nil
    local creatures = if settings.get("creatures") == "Mine first" then "mine" else nil
    planets.populate({ plants = plants, creatures = creatures })
    if plants or creatures then
        local mine = planets.mine()
        print(`your creations: {#mine.plants} plants, {#mine.creatures} creatures`)
    end
end

apply()
settings.on("changed", function()
    apply()
end)
