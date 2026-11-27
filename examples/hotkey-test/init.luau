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

-- Ctrl+Shift+S is Ribosome's screenshot key, so this returns false and ribosome.log says why.
local ok = input.bind("Ctrl+Shift+S", function() end)
print(`binding Ctrl+Shift+S worked: {ok}`)

-- A misspelled key name is an error; pcall catches it here so the rest of the script still runs.
local worked, err = pcall(input.bind, "Ctrl+Shfit+J", function() end)
print(`binding Ctrl+Shfit+J worked: {worked}; {err}`)
