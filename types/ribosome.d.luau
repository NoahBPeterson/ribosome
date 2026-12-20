-- Ribosome's script API and mod manifest, as Luau type definitions.
--
-- This file is the single description of both: editors read it (luau-lsp: add it to
-- "luau-lsp.types.definitionFiles"), `ribosome-check` checks mods against it, Ribosome's loader takes the
-- manifest's fields from it, and docs/manifest.md is generated from it. Each `---` comment documents the item
-- under it.

--- An on/off option: an Off / On pair of buttons on the mod's row in the Mods tab. Example:
---     { kind = "toggle", id = "show_hits", label = "Show hits", default = true }
export type RibosomeToggle = {
    --- Required. "toggle".
    kind: "toggle",
    --- Required. The name the mod reads the option by, with settings.get: lowercase letters, digits and
    --- underscores, starting with a letter. Example: "show_hits".
    id: string,
    --- Required. What players see in the Mods tab. Example: "Show hits".
    label: string,
    --- Optional. A sentence on what the option does.
    description: string?,
    --- Required. The setting until the player changes it: true (on) or false (off).
    default: boolean,
    --- There are no other fields.
    [string]: never,
}

--- An option with a few named values: one button per value in the Mods tab. Example:
---     { kind = "choice", id = "difficulty", label = "Difficulty", choices = { "Easy", "Hard" }, default = "Easy" }
export type RibosomeChoice = {
    --- Required. "choice".
    kind: "choice",
    --- Required. As for a toggle.
    id: string,
    --- Required. As for a toggle.
    label: string,
    --- Optional. A sentence on what the option does.
    description: string?,
    --- Required. The values, two or more, as players see them. Example: { "Easy", "Hard" }.
    choices: { string },
    --- Required. One of `choices`: the setting until the player changes it.
    default: string,
    --- There are no other fields.
    [string]: never,
}

--- One of a mod's options: a toggle or a choice.
export type RibosomeOption = RibosomeToggle | RibosomeChoice

--- The manifest of a Ribosome mod: the table that `mod.luau`, in the mod's folder, returns.
---
--- A mod is a folder in `ribosome\mods\` holding `mod.luau` (this manifest) and `init.luau` (the mod's code,
--- which runs when the game starts). Write the manifest exactly this way, as a typed local that is then
--- returned (the typed local is what lets an editor spot a misspelled field):
---
---     local mod: RibosomeManifest = {
---         id = "yourname.mod-name",
---         name = "Mod Name",
---         version = "1.0.0",
---     }
---     return mod
---
--- Only `id`, `name` and `version` are required. Ribosome loads a mod only when its manifest has no errors,
--- and a field it doesn't know is an error, so a misspelling can't go unnoticed. The manifest is data: it runs
--- with no access to the game or to Ribosome, and may only return the table.
export type RibosomeManifest = {
    --- Required. The mod's unique name: yours, a dot, then the mod's, in lowercase letters, digits and
    --- hyphens. Other mods name it this way in `dependencies`. Example: "noah.better-combat".
    id: string,

    --- Required. The name players see. Example: "Better Combat".
    name: string,

    --- Required. The mod's version: three whole numbers, major.minor.patch. Example: "1.2.0".
    version: string,

    --- Optional. Who made the mod. Example: { "Noah" }.
    authors: { string }?,

    --- Optional. One or two sentences on what the mod does.
    description: string?,

    --- Optional. The oldest Ribosome version the mod works with, major.minor or major.minor.patch;
    --- Ribosome refuses to load the mod when it is older. Example: "0.2".
    ribosome: string?,

    --- Optional. What the mod may do beyond the sandbox (files, network, ...); the player is asked to allow
    --- each. Ribosome 0.1 has no permissions yet, so this list must be empty.
    permissions: { string }?,

    --- Optional. Mods this one needs, by id, each with the oldest version that works (major.minor or
    --- major.minor.patch). They load first; if one is missing or too old, this mod doesn't load.
    --- Example: { ["someone.ui-kit"] = "1.0" }.
    dependencies: { [string]: string }?,

    --- Optional. Mods this one loads after when they are installed, by id, so their event handlers run before
    --- this mod's. Unlike `dependencies`, a mod named here that isn't installed is fine. Example: { "someone.ui-kit" }.
    loadAfter: { string }?,

    --- Optional. Mods this one loads before when they are installed, by id, so this mod's event handlers run
    --- before theirs. A mod named here that isn't installed is fine. Example: { "someone.old-combat" }.
    loadBefore: { string }?,

    --- Optional. What this mod takes over entirely, so that no other mod may: lowercase names joined by dots, like
    --- "combat.damage". When two mods that would load claim the same name, neither loads, and ribosome.log names
    --- both; the player turns one off in the Mods tab. Example: { "combat.damage" }.
    claims: { string }?,

    --- Optional. Settings players can change in the Mods tab of the options screen, in the order shown there;
    --- the mod reads them with settings.get. Each is a toggle or a choice (RibosomeToggle, RibosomeChoice).
    --- Example: { { kind = "toggle", id = "show_hits", label = "Show hits", default = true } }.
    options: { RibosomeOption }?,

    --- Any other field is a mistake (often a misspelling of one above): there are no other fields.
    [string]: never,
}

--- ribosome\settings.luau, which Ribosome writes: which mods are on, and the values of their options, by mod id.
--- Mods that aren't listed are on, with their options at their defaults.
export type RibosomeSettings = {
    [string]: {
        --- false turns the mod off: it doesn't load.
        enabled: boolean?,
        --- Option values by option id: true or false for a toggle, one of the choices for a choice.
        options: { [string]: boolean | string }?,
        --- Hotkeys, the key the mod binds = the key you want instead, like { ["F9"] = "Ctrl+F9" }. Ribosome lists
        --- each key a mod binds here, as itself, the first time the mod binds it. The Mods tab changes them too
        --- (each key's "Change..." row).
        keys: { [string]: string }?,
        --- There are no other fields.
        [string]: never,
    },
}

--- A value storage can keep: nil, a boolean, a finite number, a string, or a table of them (keys strings or
--- numbers, no cycles, at most 32 deep).
export type StorageValue = nil | boolean | number | string | { [string | number]: StorageValue }

declare storage: {
    --- This mod's saved value for `key`, or nil. A table comes back as a copy: change it, then `set` it again.
    get: (key: string) -> StorageValue,
    --- Saves `value` under `key` (nil removes it). It is written to ribosome\storage\<mod id>.luau about a second
    --- later, and is there the next time the game starts. One value can be at most 1 MB as text, and a mod's
    --- storage at most 4 MB. Storing a function or anything else outside StorageValue is an error when it runs
    --- (the type is `unknown` because Luau's table types are invariant: `{ string }` isn't a `StorageValue` table).
    set: (key: string, value: unknown) -> (),
}

--- Functions native plugins add (include/ribosome_plugin.h): plugins["<plugin>"].<name>(...). A plugin that
--- isn't installed is nil. Arguments and results are nil, booleans, numbers and strings.
declare plugins: {[string]: {[string]: (...any) -> any}}

--- What `on` and `input.bind` return: `disconnect()` removes the handler or key binding (it doesn't run again,
--- even later in the same event), and `connected` says whether it is still there. Turning a mod off in the Mods
--- tab disconnects all of its connections.
declare extern type Connection with
    --- True until disconnected.
    connected: boolean
    --- Removes the handler or key binding: `connection:disconnect()`.
    function disconnect(self): ()
end

--- A combatant: the part of a creature (vehicle, building, ...) that fights. A handle keeps the object in
--- memory while a script holds it; when the game removes the object, `destroyed` becomes true and the other
--- fields read as nil.
declare extern type Combatant with
    --- Current health. Can be set.
    health: number?
    --- 0 undamaged, 1 major damage, 2 incapacitated.
    state: number?
    --- True while hits do it no harm: the game skips a hit before any damage (combat.beforeHit still runs). Can be
    --- set. Vehicles, buildings and UFOs take hits their own way, and may not honour it.
    invulnerable: boolean
    --- True when this is the player's creature.
    isPlayer: boolean
    --- True once the game has removed the object.
    destroyed: boolean
    --- What it belongs to: "creature", "vehicle", or "other" (a building, a ship, ...).
    kind: "creature" | "vehicle" | "other"
    --- Where its object is: a vector from the centre of the planet, or nil. Read only.
    position: vector?
    --- Which way its object faces: a unit quaternion (x, y, z, w), or nil. Read only.
    orientation: {x: number, y: number, z: number, w: number}?
    --- The creature this combatant is part of, or nil (a building, a vehicle).
    creature: Creature?
end

--- A creature. A handle keeps it in memory while a script holds it; when the game removes it, `destroyed`
--- becomes true and `position` and `orientation` read as nil.
declare extern type Creature with
    --- Where it is: a vector from the centre of the planet. Read only.
    position: vector?
    --- Which way it faces: a unit quaternion (x, y, z, w), as the game stores it. Read only.
    orientation: {x: number, y: number, z: number, w: number}?
    --- Its combatant: health and damage state.
    combatant: Combatant
    --- True when this is the player's creature.
    isPlayer: boolean
    --- True once the game has removed it.
    destroyed: boolean
    --- The id of the animation it plays now, or nil.
    animation: number?
    --- True while its animation is an idle one.
    idle: boolean
    --- Play an animation (its id; ribosome.key of its name) after the current one: true when it started, false when
    --- the game has no such animation or it already plays.
    function playAnimation(self, id: number): boolean
    --- Play an animation at once, cutting the current one short. True when it started.
    function interruptAnimation(self, id: number): boolean
    --- Walk (or run, ...) to a point, as the game moves creatures: "still", "sneak", "walk" (the default) or "run".
    --- It stops `stop` from the point (1 when not given). The player's own input can take over the player's creature.
    function moveTo(self, position: vector, speed: ("still" | "sneak" | "walk" | "run")?, stop: number?): boolean
    --- Push it: the vector is added to its movement (a push of 200 moves a creature about 20 along the ground; it
    --- stays on the ground). For knockback.
    function push(self, impulse: vector): boolean
end

--- Any object in the game, from game.objects(). A handle keeps it in memory while a script holds it; when the
--- game removes it, `destroyed` becomes true and the other fields read as nil.
declare extern type GameObject with
    --- "creature", "vehicle", or "other" (a building, a ship, a plant, ...).
    kind: "creature" | "vehicle" | "other"
    --- Where it is: a vector from the centre of the planet. Read only.
    position: vector?
    --- Which way it faces: a unit quaternion (x, y, z, w). Read only.
    orientation: {x: number, y: number, z: number, w: number}?
    --- Its combatant (health, damage state), or nil when it doesn't fight.
    combatant: Combatant?
    --- True when this is the player's creature.
    isPlayer: boolean
    --- True once the game has removed it.
    destroyed: boolean
end

--- One hit, in the combat events.
export type CombatHit = {
    --- The damage. In combat.beforeHit it can be changed.
    amount: number,
    --- The kind of damage: "explosive", "heat", "melee", "culture", "bribery", "starvation", "crushing",
    --- "damageOverTime", "collision", "drowning", "healing", "blackCloud", "advertising", or "typeN".
    type: string,
    --- The damage type as a number.
    typeId: number,
    --- The combatant hit.
    target: Combatant,
    --- Who hit it, if anyone.
    attacker: Combatant?,
    hasAttacker: boolean,
    --- The target's health: before the hit in combat.beforeHit, after it in combat.afterHit.
    health: number,
    --- The target's damage state (see Combatant.state).
    state: number,
    targetIsPlayer: boolean,
    attackerIsPlayer: boolean,
    --- In combat.beforeHit: set to true and the hit doesn't happen.
    cancel: boolean,
}

--- An editor event: which editor, and its mode.
export type EditorEvent = {
    --- Which editor: "creature", "cell", "tribalAccessories", "building", "vehicleMilitaryLand", ... (the game's
    --- editor configurations), or "0x<id>" for one without a name.
    config: string,
    --- The configuration's id.
    configId: number,
    --- The editor's mode: "parts", "paint" or "play" (test drive).
    mode: string,
}

--- The editor events. "enter": after an editor opens. "leave": before it closes. "partFromPalette": a part picked
--- from the palette, before it is paid for.
export type EditorEventName = "enter" | "leave" | "partFromPalette"

--- The game events scripts can handle with ribosome.on. "combat.beforeHit" and "combat.afterHit": each hit, before
--- and after it lands. "combat.death": after a hit that leaves its target incapacitated (state 2): the creature
--- dies, the building or vehicle is destroyed. The same fields as the hit's; changes are ignored. Vehicles, buildings
--- and UFOs take hits their own way, and don't raise these events yet.
export type RibosomeEvent = "combat.beforeHit" | "combat.afterHit" | "combat.death"

declare ribosome: {
    --- Ribosome's version, e.g. "0.1.0".
    version: string,
    --- "Spore" or "Galactic Adventures".
    game: string,
    --- "Steam" or "GOG".
    store: string,
    --- The executable's build id, e.g. "ga-2024".
    build: string,
    --- Call `handler` on each game event of this name. Handlers can't wait; use task.spawn for that.
    on: (event: RibosomeEvent, handler: (hit: CombatHit) -> ()) -> Connection,
    --- The id the game gives a name: its FNV-1 hash, lowercased, as the game hashes the names of its resources,
    --- properties and messages. Example: ribosome.key("CreatureGame").
    key: (name: string) -> number,
    --- The name the game has for an id (a property's name, or a name it registered for debugging), or nil.
    nameOf: (id: number) -> string?,
}

--- The name of one of the game's properties (any case). tuning.property completes them.
export type PropertyName = string

--- tuning.property's fields: one per property name this copy of the game defines, filled in by Ribosome (in the
--- copy of this file in ribosome\types\, the first time the game starts). Where the game's code clearly shows
--- what a property does, its field says so (hover over it in the editor).
export type PropertyIds = { [string]: PropertyName }

--- A property's value: a boolean, a number (int, uint, float), a string (text, or a key as "GROUP!INSTANCE.TYPE" in
--- hex), a vector (vector3), a table ({x, y}, {x, y, z, w}, {r, g, b}, {r, g, b, a}), or a table of these (an array).
export type TuningValue = boolean | number | string | vector | { [string]: number } | { any }

declare tuning: {
    --- A property's value: `name` is a property's name (any case), its id, or "0x..."; `list` is "app" (the game's
    --- app properties, as its `prop` cheat sees them; the default) or another property list, a .prop resource, as
    --- "GROUP!INSTANCE" (names or 0x numbers). nil when the list has no such value (nor its parents).
    --- In a mod's first lines, before the game has its properties, this is an error: call it from a task.
    get: (name: PropertyName | number, list: string?) -> TuningValue?,
    --- Change a property's value, in the list now in memory (the game's .prop files aren't touched): true, or false
    --- and why not. The value must fit the property's type (its current value's, else the one the game declares).
    --- Arrays and text can't be set yet. Values the game reads each time it uses them change at once; values it
    --- copies when something is made (a creature, a city, a stage) reach only what it makes afterwards, so a mod
    --- sets its values in its first lines: they're made at the first frame, before the main menu and any save.
    --- The change isn't saved: a mod makes it again each time the game starts. Turning the mod off in the Mods tab,
    --- or `reset`, puts back the value from before its first change.
    set: (name: PropertyName | number, value: TuningValue, list: string?) -> (boolean, string?),
    --- The value from before the first change by any mod, again.
    reset: (name: PropertyName | number, list: string?) -> (),
    --- Every value of a list ("app" or "GROUP!INSTANCE"), by name ("0x..." for ids the game has no name for). For
    --- a list other than the app's, only its own entries (not its parents'). nil and why when there's no such list.
    list: (list: string?) -> ({ [string]: TuningValue }?, string?),
    --- Every property name the game registered or defines, sorted.
    names: () -> { string },
    --- The game's property names as fields, for completion and for what each does: tuning.property.egg_hatch_time
    --- is "egg_hatch_time".
    property: PropertyIds,
}

declare editor: {
    --- Call `handler` on each editor event of this name (every editor: creature, cell, building, vehicle, ...).
    on: (event: EditorEventName, handler: (e: EditorEvent) -> ()) -> Connection,
    --- Open an editor on a new creation: a config name ("creature", "building", "flora", ...; see EditorEvent.config)
    --- or its id. Returns true, or false and why not. It switches app mode, so call it from the galaxy screen or a
    --- game, not from inside another editor.
    --- `model`, "GROUP!INSTANCE.TYPE" in hex, opens that creation instead of a new one.
    open: (config: string | number, model: string?) -> (boolean, string?),
    --- Call `handler` when the player clicks the button with control id `id` in the galaxy screen's Create menu: a
    --- button the mod's own layout adds there (the game's buttons keep their own behaviour). `title`, when given,
    --- shows in the middle of the menu while the pointer is on the button, as the game's own buttons show theirs; the
    --- key of one of Ribosome's words (lang/<locale>/ribosome.txt, such as "editor.plant_small") shows that word in
    --- the game's language.
    createButton: (id: number, handler: () -> (), title: string?) -> Connection,
    --- Make plants paint: the game gives them a paint path whose shaders never shipped (a painted plant draws black);
    --- this sends them through the creature's. True once done; false when the game's code isn't as expected.
    fixFloraPaint: () -> boolean,
    --- Make the plant editor's size list (small, medium, large) readable: the rows get words instead of "FloraSmall",
    --- and a medium or large plant opens with all three sizes showing (the game scrolls the list so only the plant's
    --- row shows). The size is where a plant grows on a planet and how big it is drawn there. True once hooked; false
    --- when the game's code isn't found.
    fixPlantSizes: () -> boolean,
    --- Check plants' fruit in the plant editor. Creatures eat from small and medium plants with at least 3 fruit (on a
    --- small plant, 3 low enough to reach) and none underground; large plants need none. A notice gives the plant's
    --- fruit as it changes, and saving a plant creatures can't eat from shows why (it's saved all the same).
    --- `planets.populate` leaves such plants out. The rules are Flora Editor Reconstruction's (MIT). Returns false
    --- when this build's editor functions weren't found.
    checkPlantFruit: () -> boolean,
    --- Let a plant's branches (its limbs: stalks, curls) be selected in the plant editor: click one and its length
    --- handles show, to make it longer or shorter. The game never selects a limb that grows from a plant's root.
    --- Also keeps a very tall plant's skin at its full height, where the game would keep a shorter one.
    --- (The fix is Flora Editor Reconstruction's, MIT.) Returns false when this build's editor wasn't found.
    --- Also lets the mouse wheel zoom when it isn't on a part, and the ball at a limb's end be dragged to bend the
    --- limb, which the game allows only in other editors.
    --- The balls always show while building, at one size on the screen, and a click on one selects its limb.
    fixPlantLimbs: () -> boolean,
    --- Let the Sporepedia edit and delete plants; the game greys out Edit for a plant and its Delete does nothing.
    --- (Both fixes are Flora Editor Reconstruction's, MIT.) Returns false when either wasn't found in this build.
    fixPlantSporepedia: () -> boolean,
    --- Give the plant editor the random-name button the other editors have beside the creation's name. Its names are
    --- new ones, spelled like the plants in the game's own list for its language. Needs `editor.fixPlantSizes`.
    --- Returns false when the game's name generator wasn't found in this build.
    namePlants: () -> boolean,
}

--- A switch of app mode, for game.on("modeChanged").
export type ModeChange = {
    --- The new mode: see game.mode().
    mode: string,
    --- The mode before it; nil for the first switch after start.
    previous: string?,
}

--- A change of stage, for game.on("stageChanged").
export type StageChange = {
    --- The new stage, or nil when the player left the game (to the galaxy screen).
    stage: string?,
    --- The stage before it, or nil when there was no game.
    previous: string?,
}

declare game: {
    --- The app mode: "galaxy" (the start screen), "loading", "cell", "creature", "tribe", "civilization",
    --- "space", "editor" (the creature, cell, building, vehicle, ... editors), or "0x" and the mode's id for one
    --- Ribosome has no name for yet. nil in the first seconds after start, before the game sets its first mode.
    mode: () -> string?,
    --- The stage of the game being played: "cell", "creature", "tribe", "civilization" or "space". It stays the
    --- same in that game's editors; nil outside a game (the galaxy screen).
    stage: () -> string?,
    --- Call `handler` after each switch of app mode, or each change of stage. Returns its Connection.
    on: ((event: "modeChanged", handler: (e: ModeChange) -> ()) -> Connection)
        & ((event: "stageChanged", handler: (e: StageChange) -> ()) -> Connection),
    --- The player's creature's combatant, or nil when there is none.
    player: () -> Combatant?,
    --- Every object in the game now that has a place in the world (creatures, vehicles, buildings, ...), or only
    --- those of one kind. Empty outside a game.
    objects: (kind: ("creature" | "vehicle" | "other")?) -> { GameObject },
    --- Pause the game for this mod: it stays paused while any mod holds a pause, whatever the player clicks, until
    --- each pause is released with resume. Mods count their own pauses; turning a mod off releases its pauses.
    --- True when it held one.
    pause: () -> boolean,
    --- Release one of this mod's pauses.
    resume: () -> (),
    --- True while the game is paused (by the player, a cinematic, a dialog or a mod).
    paused: () -> boolean,
    --- The length of a day on the planet now, in seconds (the game's default is 960), or nil.
    dayLength: () -> number?,
    --- Make days on the planet this many seconds long: true, or false with no planet. Not saved, and the game sets
    --- its own length again when a planet loads.
    setDayLength: (seconds: number) -> boolean,
}

declare console: {
    --- Run a line in the game's cheat console, as typed there (Ctrl+Shift+C): "levels -unlock", "addDNA". True
    --- when it ran; false for a command the game doesn't have or a line it couldn't parse (the console shows why).
    --- Logged in ribosome.log.
    run: (line: string) -> boolean,
}

--- A message the game sent: its id.
export type GameMessage = {
    id: number,
}

declare messages: {
    --- Call `handler` each time the game sends the message with this id (the game's messages are its own events:
    --- a key press, a mission's change, a creature's death). Message ids are hashes of names: ribosome.key. A
    --- message a script's own call sends is handled at the next frame. Returns its Connection.
    on: (id: number, handler: (message: GameMessage) -> ()) -> Connection,
    --- Send a message with no data, to the game and to scripts. Only for messages that carry none: a game
    --- handler that expects data may crash.
    send: (id: number) -> (),
}

declare audio: {
    --- Play one of the game's sounds by name; at a position on the planet (3D), or everywhere (2D). Returns its id
    --- (for stop), or nil when the game's sound functions weren't found. A name the game doesn't have plays nothing.
    play: (name: string, position: vector?) -> number?,
    --- Stop a sound play started.
    stop: (id: number) -> (),
    --- Stop every sound this mod started.
    stopAll: () -> (),
    --- A volume of the game's settings, 0 to 1: "master", "effects", "music" or "voices".
    volume: (group: "master" | "effects" | "music" | "voices") -> number?,
    --- Set a volume, 0 to 1. This is the player's setting (the game saves it): turning the mod off puts back the
    --- player's own. True when set.
    setVolume: (group: "master" | "effects" | "music" | "voices", volume: number) -> boolean,
    --- True while the game's sound is muted.
    muted: () -> boolean,
    --- Mute or unmute the game's sound (the player's setting; turning the mod off puts it back). True when done.
    mute: (on: boolean) -> boolean,
}

--- An effect's look, each a scale from 0 to 100 (1 as the effect is made): `emit` strength (how many particles),
--- particle `size`, particle `life`, emit `rate`, `alpha` (opacity).
type EffectParams = { emit: number?, size: number?, life: number?, rate: number?, alpha: number? }
type WeatherEffects = {
    ambient: (number | string)?,
    inStorm: (number | string)?,
    storm: (number | string)?,
    localStorm: (number | string)?,
}
type WeatherEffectIds = {
    ambient: number,
    inStorm: number,
    storm: number,
    localStorm: number,
    phases: { ambient: { number }, inStorm: { number }, storm: { number }, localStorm: { number } },
}

declare planet: {
    --- True while a planet is loaded (creature, tribe, civilization stages, and on a planet in space).
    loaded: () -> boolean,
    --- The distance from the planet's centre to the ground below (or above) a position, or nil with no planet.
    --- Positions are vectors from the planet's centre, as Creature.position.
    radiusAt: (position: vector) -> number?,
    --- The ground's height above sea level at a position (below sea level: negative), or nil.
    heightAt: (position: vector) -> number?,
    --- How deep the water is at a position (0 on land), or nil.
    waterDepth: (position: vector) -> number?,
    --- The distance from the planet's centre to sea level, or nil.
    seaLevel: () -> number?,
    --- The point on the ground in a direction from the planet's centre (any length), or nil: to put something on
    --- the ground.
    surface: (direction: vector) -> vector?,
    --- Stop the planet's weather effects (false): a storm stops at once. True lets them run again; it doesn't bring
    --- back a storm already stopped. True when done.
    weather: (on: boolean) -> boolean,
    --- Start a thunderstorm at a point on the planet (a creature's position, say) for that many seconds (90 when not
    --- given; the game's own rain storms last 90): the storm the game's random rain event brings. False and why when
    --- there's none: the game shows storms only with Effects set to High, on planets with an atmosphere.
    storm: (position: vector, seconds: number?) -> (boolean, string?),
    --- The weather's effects: with no argument, the ids in use. With a table, use those effects from now on, on
    --- this planet: `ambient` (always on around the camera), `inStorm` (around the camera inside a storm: the
    --- rain), `storm` (the storms that roam the planet), `localStorm` (the one `storm` and the rain event start); an
    --- id or a name. Each goes to every temperature the planet can have. The ambient and in-storm effects restart
    --- at once; storms already going keep theirs. Put back when the mod is turned off. `phases` lists, for each
    --- kind, its id per temperature: ambient ice, cold, warm, hot, lava; the others cold, warm, hot.
    weatherEffects: (effects: WeatherEffects?) -> (WeatherEffectIds?, string?),
    --- How the weather's ambient or in-storm effect looks, held until changed, cleared (nil) or the mod is turned
    --- off, also when the game starts the effect again: `emit` how many particles, `size`, `life`, `rate` and `alpha`
    --- (each a scale, 1 as the effect is made; the game sets `alpha` to the planet's atmosphere, 0 to 1).
    weatherParams: (kind: "ambient" | "inStorm", params: EffectParams?) -> (),
    --- Hold the weather's in-storm look on everywhere (true), as if the camera were inside a storm, or give it
    --- back to the game (false). The game's effects draw their storm parts (rain, snow) only while it's on.
    stormy: (on: boolean) -> (),
    --- Make the weather's effects look as on an ice, cold, warm, hot or lava planet (they draw different parts for
    --- each), held until nil gives the planet its own back or the mod is turned off.
    climate: (name: ("ice" | "cold" | "warm" | "hot" | "lava")?) -> (),
}

declare space: {
    --- The id of the player's empire, or nil.
    playerEmpire: () -> number?,
    --- Every empire's id (the player's too), from the game's own list; empty outside a game with empires.
    empires: () -> { number },
    --- An empire's money (by id; none: the player's), or nil.
    money: (empire: number?) -> number?,
    --- Set an empire's money (0 to 99,999,999). True when done.
    setMoney: (amount: number, empire: number?) -> boolean,
    --- Add to an empire's money (negative: take away; it stays from 0 to 99,999,999). True when done.
    addMoney: (amount: number, empire: number?) -> boolean,
    --- How empire a feels about empire b, -10 to 10, or nil (the game has no relationships outside its tribe,
    --- civilization and space stages).
    relationship: (a: number, b: number) -> number?,
    --- True when the two empires are at war (nil: no relationships here).
    atWar: (a: number, b: number) -> boolean?,
    --- True when the two empires are allies (nil: no relationships here).
    allied: (a: number, b: number) -> boolean?,
    --- End a war between two empires; it does nothing when they aren't at war. True when the game was asked.
    makePeace: (a: number, b: number) -> boolean,
    --- Make two empires allies (and end any war between them). True when the game was asked.
    makeAlliance: (a: number, b: number) -> boolean,
    --- Start a war between two empires (ending any alliance); it does nothing when they're already at war. True
    --- when the game was asked.
    makeWar: (a: number, b: number) -> boolean,
}

declare effects: {
    --- Play one of the game's visual effects (its id, or its name, hashed as the game does), at a point on the
    --- planet (up away from its centre) or, without one, where the effect itself places it; scale 1 when not given.
    --- A handle for effects.stop, or nil and why when the game has no such effect. A mod's effects stop when it's
    --- turned off.
    play: (effect: number | string, position: vector?, scale: number?) -> (number?, string?),
    --- Stop an effect this mod started. True when it was one.
    stop: (handle: number) -> boolean,
    --- Change how one of the mod's effects looks (see `EffectParams`): true, or false when it isn't one of them.
    params: (handle: number, params: EffectParams) -> boolean,
    --- Move one of the mod's effects to a point (up away from the planet's centre), scaled: true, or false when
    --- it isn't one of them.
    move: (handle: number, position: vector, scale: number?) -> boolean,
}

declare civ: {
    --- The player's money in the civilization stage, or nil.
    money: () -> number?,
    --- Spend the player's money in the civilization stage (negative: add). True when done.
    spend: (amount: number) -> boolean,
}

declare ui: {
    --- Show `text` to the player as a notice in the game's event log, at the bottom left of the screen, in front
    --- of the stage's own windows (in the creature stage, over the minimap), for `seconds` (at most 60; 0 or none:
    --- the game's own duration, two minutes). A notice is one line about 30 characters wide: longer text is cut
    --- short with "…" (at most 500 bytes). Returns true when it was shown, false when the game has no event log
    --- yet (the first seconds after start). The game clears its notices when a stage's opening cinematic ends
    --- (seen in the creature stage), so a message shown during it is gone by the time the player can play.
    message: (text: string, seconds: number?) -> boolean,
}

declare planets: {
    --- Choose the plants and creatures the game puts on planets it sets up for the creature stage from now on.
    --- `plants` and `creatures`: "mine" (the player's own creations, from their EditorSaves.package; Sporepedia
    --- downloads aren't theirs), a list of creation ids, or nil for the game's own choice. Only the game's picks that
    --- one of them fits are changed: each plant the game picks of a size (small, medium, large) the chosen plants
    --- have becomes one of them, and each creature role (diet, size, ...) a chosen creature fits gets that creature.
    --- A planet already set up keeps its species. The last call wins; nil (or no argument) is the game's choice
    --- again, as is turning the calling mod off. Example: planets.populate({ plants = "mine" }).
    --- `fruit`: "needed" (the default) leaves out small and medium plants creatures can't eat from (fewer than 3
    --- fruit; on a small plant, fewer than 3 within reach; or one underground; the rules of
    --- `editor.checkPlantFruit`); "any" takes them too.
    populate: (choice: { plants: ("mine" | { number })?, creatures: ("mine" | { number })?, fruit: ("needed" | "any")? }?) -> (),
    --- The player's own creations (in their EditorSaves.package), by id: { plants = { ... }, creatures = { ... } }.
    mine: () -> { plants: { number }, creatures: { number } },
    --- Has the game make the models of the player's own plants (and of those given to populate) that have none yet, in
    --- the background, and returns how many still have none. A planet shows a plant only when it has its models as the
    --- planet loads, and populate leaves out plants that don't: call this at the main menu, again every few seconds.
    buildPlants: () -> number,
    --- Where a planet has a plant that was deleted, grow one of the game's own plants of its size instead (always the
    --- same one for a plant; the planet's saved plants are left as they are). Without it, nothing grows there. (The
    --- idea is Flora Editor Reconstruction's, MIT.) Returns false when this build's plant lookup wasn't found.
    replaceDeletedPlants: () -> boolean,
}

declare creations: {
    --- The id of every creation (creature, building, vehicle, ...) the game has a baked model of: one it has shown
    --- since its cache (GraphicsCache.package) was last cleared, or one that ships baked.
    list: () -> { number },
    --- Write the creation's baked model to <Documents>\My Spore Creations\Exports\0x<id>.glb (glTF 2.0: its finest level of detail,
    --- normals, texture coordinates, the baked texture and normal map, and the bones' weights as a skin, on a skeleton estimated from
    --- the weights). Returns the file's path,
    --- or nil and why not (no baked model yet, a format it can't read). `name`: the file's name instead of 0x<id>
    --- (letters, digits, - and _).
    export: (id: number, name: string?) -> (string?, string?),
    --- The id of the player's creature's species (its creation: pass it to export), or nil outside a game.
    player: () -> number?,
    --- The id of the creation open in an editor, or nil and why not (not in an editor; not saved yet, so no id).
    editing: () -> (number?, string?),
    --- Queue a full bake of the creation (as the game's "baker -bake -force" cheat does). True, or false and why not.
    --- The bake runs over the next frames: wait until baking(id) is false, then export it.
    bake: (id: number) -> (boolean, string?),
    --- True until the bake that bake(id) queued has written a new model (at most 120 s); then false, and why when
    --- no new model came.
    baking: (id: number) -> (boolean, string?),
    --- Bake what the editor shows now, unsaved edits included, as a temporary copy (the player's creation isn't
    --- touched): the copy's id (wait until baking(id) is false, then export it), or nil and why not.
    bakeEditing: () -> (number?, string?),
}

declare task: {
    --- Pause the running task for `seconds` (0 or none: until the next frame). Not in event handlers.
    wait: (seconds: number?) -> (),
    --- Run `fn` as a new task, from the next frame.
    spawn: <A...>(fn: (A...) -> (), A...) -> (),
    --- Run `fn` as a new task after `seconds`.
    delay: <A...>(seconds: number, fn: (A...) -> (), A...) -> (),
}

declare input: {
    --- Call `handler` (as a task, so it can wait) each time the player presses `keys` while Spore is the active
    --- window. `keys` is a key, after any modifiers: "Ctrl+Shift+H", "Alt+F5", "F9". Modifiers are Ctrl, Shift
    --- and Alt, and must match exactly ("Ctrl+H" doesn't fire on Ctrl+Shift+H). Keys are A-Z, 0-9, F1-F12,
    --- Numpad0-Numpad9, Space, Enter, Tab, Escape, Backspace, Insert, Delete, Home, End, PageUp, PageDown, Up,
    --- Down, Left and Right. The game sees the key too. A key name that doesn't exist is an error. Returns the
    --- binding's Connection, or nil (and says why in ribosome.log) when Ribosome or another mod already uses the
    --- combination.
    bind: (keys: string, handler: () -> ()) -> Connection?,
}

--- One of a mod's options, changed by the player in the Mods tab while the game runs.
export type SettingChange = {
    --- The option's id, as in mod.luau.
    id: string,
    --- Its new value: true or false for a toggle, the chosen value for a choice.
    value: boolean | string,
}

declare settings: {
    --- The value of one of this mod's options (declared in its mod.luau): true or false for a toggle, the
    --- chosen value for a choice. An id the mod doesn't declare is an error. Changes in the Mods tab show here
    --- at once.
    get: (id: string) -> boolean | string,
    --- "changed": `handler` runs when the player changes one of this mod's options in the Mods tab (only this
    --- mod's). Turning a mod off in the Mods tab stops it at once (its handlers, tasks and hotkeys go), and
    --- turning it on runs its init.luau.
    on: (event: "changed", handler: (change: SettingChange) -> ()) -> Connection,
}
