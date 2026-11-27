-- Example: code that never stops. Ribosome stops each run when it passes its time limit, logs an error, and
-- the game carries on. Expect three errors in ribosome.log, then the "still running" line.
local function forever()
    local n = 0
    while true do
        n += 1
    end
end

-- 1. A task that loops forever, 3 seconds in (limit 100 ms).
task.delay(3, function()
    print("1: looping forever in a task")
    forever()
end)

-- 2. A spawned task, 4 seconds in: a stopped task must not take other tasks with it.
task.delay(4, function()
    task.spawn(function()
        print("2: looping forever in a spawned task")
        forever()
    end)
end)

-- 3. This script's own top level, 5 seconds in.
task.wait(5)
task.delay(1, function()
    print("still running: the scheduler survived all three")
end)
print("3: looping forever in the script's top level")
forever()
