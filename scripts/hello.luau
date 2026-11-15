-- Milestone 1: proves Ribosome loaded into the game and runs Luau.
print(`Hello from {_VERSION}, Ribosome {ribosome.version}`)
print(`Running in {ribosome.game} ({ribosome.store}), build {ribosome.build}`)

-- The sandbox: the standard libraries have no file, process or network access.
print(`io is {typeof(io)}, os.execute is {typeof(os.execute)}`)
