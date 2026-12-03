-- Example: the player's creature (game.player().creature) and its position, a vector from the planet's centre.
local last: vector? = nil
while true do
    local me = game.player()
    local creature = if me then me.creature else nil
    if creature and creature.position then
        local p = creature.position
        local moved = if last then vector.magnitude(p - last) else 0
        print(string.format("creature: at (%.1f, %.1f, %.1f), %.1f from the planet's centre, moved %.1f; player %s, same combatant %s",
            p.x, p.y, p.z, vector.magnitude(p), moved, tostring(creature.isPlayer), tostring(creature.combatant == me)))
        local q = creature.orientation
        if q then
            print(string.format("creature: orientation (%.3f, %.3f, %.3f, %.3f), length %.3f", q.x, q.y, q.z, q.w,
                math.sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w)))
        end
        local c = creature.combatant
        local cp = c.position
        print(string.format("creature: the combatant says kind %s, at %s (the same place: %s)", c.kind,
            tostring(cp), tostring(cp ~= nil and vector.magnitude(cp - p) < 0.01)))
        last = p
    end
    task.wait(2)
end
