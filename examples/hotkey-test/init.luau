-- Example: hotkeys. Ctrl+Shift+H prints your creature's health; F9 counts down from 3, waiting a second
-- between numbers (a hotkey's handler is a task, so it can wait).
input.bind("Ctrl+Shift+H", function()
    local me = game.player()
    if me then
        print(`your health: {me.health}`)
    else
        print("no creature to report on (not in a game)")
    end
end)

input.bind("F9", function()
    for n = 3, 1, -1 do
        print(`F9: {n}`)
        task.wait(1)
    end
    print("F9: done")
end)

-- Ctrl+Shift+S is Ribosome's screenshot key, so this returns nil and ribosome.log says why.
local taken = input.bind("Ctrl+Shift+S", function() end)
print(`binding Ctrl+Shift+S worked: {taken ~= nil}`)
-- Ctrl+Shift+A belongs to the graphics plugin (anti-aliasing) when graphics.dll is installed and its debug keys
-- are on (ribosome.ini [graphics] hotkeys=1): nil again. Otherwise the mod gets it.
local plugins = input.bind("Ctrl+Shift+A", function() end)
print(`binding Ctrl+Shift+A worked: {plugins ~= nil}`)

-- A binding can be removed: F10 works three times, then disconnects itself.
local presses = 0
local f10: Connection?
f10 = input.bind("F10", function()
    presses += 1
    print(`F10: press {presses} of 3`)
    if presses == 3 and f10 then
        f10:disconnect()
        print(`F10: disconnected (connected = {f10.connected}); pressing it again does nothing`)
    end
end)

-- A misspelled key name is an error; pcall catches it here so the rest of the script still runs.
local worked, err = pcall(input.bind, "Ctrl+Shfit+J", function() end)
print(`binding Ctrl+Shfit+J worked: {worked}; {err}`)
