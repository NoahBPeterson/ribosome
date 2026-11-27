-- Example: storage, a mod's saved data. Counts the game starts it has seen, and keeps the last ten editors opened;
-- both survive a restart (ribosome\storage\ribosome.storage-test.luau).
local starts = (storage.get("starts") :: number?) or 0
starts += 1
storage.set("starts", starts)
print(`game started {starts} time{if starts == 1 then "" else "s"} with this mod`)

local editors = (storage.get("editors") :: { string }?) or {}
print(`editors opened before (last 10, saved): {if #editors == 0 then "none yet" else table.concat(editors, ", ")}`)
editor.on("enter", function(e)
    table.insert(editors, e.config)
    if #editors > 10 then
        table.remove(editors, 1)
    end
    storage.set("editors", editors)
    print(`saved: {table.concat(editors, ", ")}`)
end)

-- Only data can be stored; a function is an error.
local ok, err = pcall(storage.set, "bad", function() end)
print(`storing a function worked: {ok}; {err}`)
