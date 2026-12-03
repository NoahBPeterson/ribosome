-- Example: game.objects(), every object in the game with a place in the world.
while true do
    task.wait(10)
    local all = game.objects()
    local counts: { [string]: number } = { creature = 0, vehicle = 0, other = 0 }
    local fighters = 0
    local me: GameObject? = nil
    for _, o in all do
        counts[o.kind] += 1
        if o.combatant then
            fighters += 1
        end
        if o.isPlayer then
            me = o
        end
    end
    print(string.format("objects: %d (%d creatures, %d vehicles, %d other), %d that fight", #all, counts.creature,
        counts.vehicle, counts.other, fighters))
    local player = game.player()
    if me and me.position then
        local here = me.position
        print(string.format("objects: the player's object has the player's combatant: %s, the same place as it: %s",
            tostring(me.combatant == player), tostring(player ~= nil and player.position == here)))
        type Near = { o: GameObject, d: number }
        local near: { Near } = {}
        for _, o in all do
            local p = o.position
            if p and not o.isPlayer then
                table.insert(near, { o = o, d = vector.magnitude(p - here) })
            end
        end
        table.sort(near, function(a: Near, b: Near) return a.d < b.d end)
        for i = 1, math.min(5, #near) do
            local o = near[i].o
            local c = o.combatant
            print(string.format("objects:   %s at %.1f%s", o.kind, near[i].d,
                if c then string.format(", health %s", tostring(c.health)) else ""))
        end
    end
    -- vehicles (civilization stage): where each is and its health
    for i, v in game.objects("vehicle") do
        if i > 5 then
            break
        end
        local p = v.position
        local c = v.combatant
        print(string.format("objects: vehicle %d at %s, %.1f from the centre, health %s", i, tostring(p),
            if p then vector.magnitude(p) else 0, if c then tostring(c.health) else "-"))
    end
end
