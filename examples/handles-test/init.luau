-- Example: handles, the scheduler and options. Keeps hold of every creature you fight, checks every two seconds
-- whether the game has removed any of them, and never lets your health fall below the "Lowest health" option.
local floor = tonumber(settings.get("floor") :: string) or 5
local report = settings.get("report") == true
print(`lowest health {floor}; reporting saves: {report}`)

-- Options changed in the Mods tab arrive at once.
settings.on("changed", function(change)
    if change.id == "floor" then
        floor = tonumber(change.value :: string) or floor
    elseif change.id == "report" then
        report = change.value == true
    end
    print(`option {change.id} is now {change.value}: lowest health {floor}, reporting saves: {report}`)
end)
local held: { [string]: Combatant } = {}  -- name -> Combatant
local downs: { [string]: boolean } = {}  -- names already reported as down
local saves = 0  -- saves since the last report (reports come every two seconds, not every hit)
local lastType = ""

ribosome.on("combat.afterHit", function(hit)
    local me = game.player()
    if me and hit.target == me and (me.health or 0) < floor then
        me.health = floor
        saves += 1
        lastType = `{hit.type} ({hit.typeId}), {hit.amount} damage, attacker: {hit.hasAttacker}`
    end

    local other = if hit.target.isPlayer then hit.attacker else hit.target
    if other and not held[tostring(other)] then
        held[tostring(other)] = other
        print(`now holding {other}: health {other.health}, state {other.state}`)
    end
end)

task.delay(5, function()
    print("the scheduler works: this ran 5 seconds after the game loaded the scripts")
end)

-- The script's top level keeps running as a task: check the held creatures every two seconds.
while true do
    task.wait(2)
    if saves > 0 then
        if report then
            print(`you were saved {saves} time{if saves == 1 then "" else "s"}: health set back to {floor} (last hit: {lastType})`)
        end
        saves = 0
    end
    for name, c in held do
        if c.destroyed then
            print(`{name} was removed from the game`)
            held[name] = nil
        elseif c.state == 2 and not downs[name] then
            downs[name] = true
            print(`{name} is down (health {c.health}), not yet removed`)
        end
    end
end
