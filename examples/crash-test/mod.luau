local mod: RibosomeManifest = {
    id = "ribosome.crash-test",
    name = "Crash test",
    version = "1.0.0",
    description = "Calls a native function that crashes, in pcall, a coroutine and a task, to show that the crash is the call's error and the game and the script carry on. Needs [debug] crash_test=1 in ribosome.ini.",
}
return mod
