-- Each time the stage changes, write it to the log.
game.on("stageChanged", function(e)
    print(`stage: {e.previous or "none"} -> {e.stage or "none"}`)
end)

-- F9: the stage now, as a message on screen.
input.bind("F9", function()
    local stage = game.stage()
    ui.message(if stage then `You are in the {stage} stage` else "You are not in a game")
end)

print("first-mod is ready")
