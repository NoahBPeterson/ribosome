local mod: RibosomeManifest = {
    id = "ribosome.handles-test",
    name = "Never die",
    version = "1.1.0",
    description = "Holds the creatures you fight and keeps your health from falling below a floor you choose.",
    options = {
        {
            kind = "choice",
            id = "floor",
            label = "Lowest health",
            description = "Your health is set back to this whenever a hit takes it lower.",
            choices = { "1", "5", "10" },
            default = "5",
        },
        {
            kind = "toggle",
            id = "report",
            label = "Report saves",
            description = "Write a line to ribosome.log every two seconds while you are being saved.",
            default = true,
        },
    },
}
return mod
