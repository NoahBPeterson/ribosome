local mod: RibosomeManifest = {
    id = "ribosome.order-test",
    name = "Order test",
    version = "1.0.0",
    description = "Loads before Hello (loadBefore), and adds an editor handler five seconds after the game starts.",
    loadBefore = { "ribosome.hello" },
}
return mod
