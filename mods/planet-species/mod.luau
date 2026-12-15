local mod: RibosomeManifest = {
    id = "ribosome.planet-species",
    name = "Planet Species",
    version = "1.0.0",
    description = "Puts your own plants and creatures on creature-stage planets. With \"Mine first\", every plant the game picks of a size you have made becomes one of yours (small and medium plants need 3 fruit for creatures to eat, unless you choose to use plants without fruit too), and every creature role one of your creatures fits gets it. Planets set up before the change keep their species. For an exact list, a mod can call planets.populate with creation ids.",
    options = {
        { kind = "choice", id = "plants", label = "Plants", choices = { "Spore's mix", "Mine first" }, default = "Spore's mix" },
        { kind = "choice", id = "fruit", label = "Plants without fruit", choices = { "Leave out", "Use them too" }, default = "Leave out" },
        { kind = "choice", id = "creatures", label = "Creatures", choices = { "Spore's mix", "Mine first" }, default = "Spore's mix" },
    },
}
return mod
