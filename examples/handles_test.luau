-- Example: handles to creatures. Keeps hold of every creature you fight, reports when the game removes one,
-- and never lets your health fall below 5 (so fights can't kill you).
local held = {}  -- name -> Combatant

ribosome.on("combat.afterHit", function(hit)
    local me = game.player()
    if me and hit.target == me and me.health < 5 then
        me.health = 5
        print(`you were saved: health set back to 5`)
    end

    local other = if hit.target.isPlayer then hit.attacker else hit.target
    if other and not held[tostring(other)] then
        held[tostring(other)] = other
        print(`now holding {other}: health {other.health}, state {other.state}`)
    end

    for name, c in held do
        if c.destroyed then
            print(`{name} was removed from the game`)
            held[name] = nil
        end
    end
end)
