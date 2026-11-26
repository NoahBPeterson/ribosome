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
        print(`hit {hits}: {hit.amount} {hit.type}{if hit.hasAttacker then " (has an attacker)" else ""}`)
    end
end)
