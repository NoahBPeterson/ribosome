-- Example: load order, and a handler added after startup.
-- By id this mod would load after ribosome.hello; loadBefore puts it first, so this line comes before Hello's.
print("order test: loaded before Hello")

-- The editor hooks wait for a handler, so one added later still works.
task.delay(5, function()
    editor.on("enter", function(e)
        print(`order test: late handler saw the {e.config} editor open`)
    end)
    print("order test: editor handler added 5 seconds after start")
end)
