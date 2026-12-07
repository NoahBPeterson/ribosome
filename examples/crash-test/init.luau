-- A native function that crashes (crashTest, with [debug] crash_test=1) gives its call an error, as any failing call
-- does: caught by pcall, or ending the task with it in the log. The game and the other scripts carry on.
local crash: ((string?) -> number)? = (_G :: any).crashTest
if not crash then
    print("crash-test: no crashTest (set [debug] crash_test=1 in ribosome.ini)")
    return
end
local crashNow: (string?) -> number = crash

task.spawn(function()
    task.wait(1)
    for _, kind in { "read", "call" } do
        local ok, err = pcall(crashNow, kind)
        print(`crash-test: pcall {kind}: {ok}, {err}`)
    end
    local co = coroutine.create(function() return crashNow("read") end)
    local ok, err = coroutine.resume(co)
    print(`crash-test: coroutine: {ok}, {err}`)
    print("crash-test: still running after the caught crashes")
    task.wait(1)
    crashNow("read")
    print("crash-test: not reached")
end)

task.spawn(function()
    task.wait(4)
    print("crash-test: done")
end)
