-- Example: the combat events. Logs every hit, and makes melee hits three times as strong (for everyone,
-- the player included), so the change is easy to see in a fight.
local hits = 0

ribosome.on("combat.beforeHit", function(hit)
    if hit.type == "melee" then
        hit.amount *= 3
    end
end)

ribosome.on("combat.afterHit", function(hit)
    hits += 1
    if hits <= 200 then
        local who = if hit.targetIsPlayer then "you were hit" elseif hit.attackerIsPlayer then "you hit" else "hit"
        print(`{who}: {hit.amount} {hit.type}, health now {hit.health}, state {hit.state}`)
    end
end)
