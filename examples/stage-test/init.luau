-- game.mode(), game.stage() and their change events: each change is printed (test drives wait on these lines)
-- and shown to the player.
print(`stage-test: at start, mode {game.mode() or "none"}, stage {game.stage() or "none"}`)
game.on("modeChanged", function(e)
    print(`stage-test: mode {e.previous or "none"} -> {e.mode}; game.mode() {game.mode()}`)
end)
game.on("stageChanged", function(e)
    print(`stage-test: stage {e.previous or "none"} -> {e.stage or "none"}; game.stage() {game.stage() or "none"}`)
    if e.stage then
        task.delay(5, function()
            ui.message(`Stage: {e.stage}`)
        end)
    end
end)
