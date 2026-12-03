-- Example: calling a native plugin's script functions (examples/plugins/hello-native).
local hello = plugins["hello-native"]
if not hello then
    print("plugin test: hello-native isn't loaded (put hello-native.dll in ribosome\\plugins\\)")
    return
end
print("plugin test: add(2, 3) = " .. tostring(hello.add(2, 3)))
local ok, err = pcall(hello.add, "two", 3)
print("plugin test: add(\"two\", 3) fails: " .. tostring(not ok) .. ", " .. tostring(err))
while true do
    task.wait(10)
    print("plugin test: " .. tostring(hello.stats()))
end
