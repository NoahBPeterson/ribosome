-- ui.message: a notice in the game's event log. One at start (false: the event log comes a few seconds later), one
-- each time F8 is pressed, and one every 4 seconds (logged once the game shows them; for test drives).
local presses = 0
input.bind("F8", function()
    presses += 1
    local shown = ui.message(`UI test: F8 pressed {presses} time{if presses == 1 then "" else "s"} (ünïcödé ok)`, 8)
    print(`ui-test: F8 message {presses} shown: {shown}`)
end)
print(`ui-test: at start, shown: {ui.message("UI test: loaded")}`)
task.spawn(function()
    local n = 0
    while true do
        task.wait(4)
        n += 1
        local shown = ui.message(`UI test: tick {n}`, 6)
        if shown then
            print(`ui-test: tick {n} shown`)
        end
    end
end)
