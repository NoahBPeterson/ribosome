-- Example: the editor events. Logs each editor opening and closing, and each part picked from the palette.
local picked = 0

editor.on("enter", function(e)
    picked = 0
    print(`editor opened: {e.config} ({e.configId}), mode {e.mode}`)
end)

editor.on("partFromPalette", function(e)
    picked += 1
    print(`part {picked} picked from the palette in the {e.config} editor, mode {e.mode}`)
end)

editor.on("leave", function(e)
    print(`editor closing: {e.config}, mode {e.mode}, {picked} parts picked`)
end)
