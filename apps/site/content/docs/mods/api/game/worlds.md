---
title: worlds
description: "game.worlds. The planets of the game, one World each, with their blocks, matter, calendar and events."
---

# game.worlds

The planets of the game, one `World` each: their blocks, what those blocks are doing, and their
days and seasons.

```ts
interface Worlds {
    // A world by the name server.config.ts gave it. Throws WORLD_UNKNOWN.
    get(name: WorldName): World
    list(): readonly World[]

    // A temporary copy of a world, as it is now or as it starts: for a match, or a trial.
    instance(from: WorldName, e?: { from?: "now" | "start" }): Promise<Instance>

    // Something happened in any world. See Events.
    on<E extends keyof WorldEvents>(event: E, fn: (e: WorldEvents[E]) => void): Disposer
}
```

```ts
interface Instance extends World {
    // Throw it away: its land, its bodies, and what mods kept for it.
    close(): Promise<void>
}
```

Most code never asks for a world by name: the event that called it hands it one, as
`{ world, pos }`. A game has several, and code that assumed one would be wrong on all the
others.

## Instances

*Not yet: as designed.*

```ts
const match = await game.worlds.instance("arena", { from: "start" })
for (const p of team) p.place(match.spawn, match)
// …
await match.close()
```

Twenty matches on one arena, or a hundred trials of one scenario, are twenty or a hundred
instances of one world, each its own copy, running side by side and thrown away when done. An
instance is a full world while it lasts, and saved like one, so a server restart doesn't lose a
match in progress.

## World

```ts
interface World {
    readonly name: WorldName       // "home", "moon"; "world" where the world isn't a planet
    readonly calendar: Calendar
    readonly spawn: Vec3           // where players new to this world land. Throws NOT_PLACED if there's no land
    readonly store: Store          // what this mod keeps for this world. see mod

    // The y you stand at on a column, as the land was made (built or dug since isn't counted);
    // over water, its surface. Throws WRONG_WORLD for a seam, or a column of another world.
    ground(x: number, z: number): number

    // Blocks. A place on another world throws WRONG_WORLD; land nobody has been to isn't made
    // (NOT_MADE) until `load` makes it; an area is at most 64³ (AREA_TOO_LARGE).
    load(area: Area): Promise<void>    // have the land there made: resolves once it is
    get(pos: Vec3): BlockName | "air"
    find(area: Area, block: BlockName | "air"): readonly Vec3[]

    // Building. Each creates and destroys matter: see Conserving, and not.
    set(pos: Vec3, block: BlockName | "air"): void
    fill(area: Area, block: BlockName | "air"): void
    replace(area: Area, from: BlockName | "air", to: BlockName | "air"): void
    copy(area: Area): Structure    // a build, as data: keep it in a store
    paste(structure: Structure, at: Vec3, e?: { air?: "keep" | "replace" }): void

    // Who may break and place in an area. See guard.
    guard(area: Area, rule: GuardRule): Disposer

    // Something to do at a place: "Hold F: Open the door · 750". See Prompts.
    prompt(area: Area, opts: PromptOpts, fn: (player: Player) => void): { remove(): void }

    readonly matter: WorldMatter
    readonly bodies: Bodies
    readonly weather: { at(pos: Vec3): WeatherReading | null }   // null: a world with no weather

    // One of a mod's sounds ("hello:door": its assets/sounds/door.ogg), heard from a place.
    sound(name: string, pos: Vec3, e?: { gain?: number; distance?: number }): void

    on<E extends keyof WorldEvents>(event: E, fn: (e: WorldEvents[E]) => void): Disposer
}
```

`fill`, `replace` and `paste` write their area at once: lit once and sent once, however many blocks it
holds, so a whole map put down costs about what one wall does. An area is at most 64 on a side.

*Not yet:* `planet`, `players`, `regenerate`, `keep`, `drop`, `climate` (long-run averages),
turning a structure as it's pasted, pasting one a mod ships in `assets/structures/`, and
`game.worlds.instance`. Each throws NOT_WIRED.

### Conserving, and not

Almost everything in Terraverse conserves: matter moves, burns and reacts, but it's never made
from nothing, and energy and time are kept. The game's rules are built from calls that keep it
that way: `matter.heat`, a player digging, a reaction you declared.

Some calls don't, and say so: `set`, `fill`, `paste`, `drop`, `matter.put`, `bodies.spawn`. They
make and unmake matter at will, which is what building, setting up an arena, running an admin
tool or starting an experiment needs. Use them for those, and the universe stays honest
everywhere else.

### guard

```ts
interface GuardRule {
    break?: Allow                  // who may break here
    place?: Allow                  // who may place here
    reason?: string                // what a player refused is told
}
type Allow = "anyone" | "nobody" | PermissionName
```

```ts check
world.guard(spawnArea, { break: "core:build_spawn", place: "core:build_spawn", reason: "Spawn is protected." })
```

A guard is a rule, not a function: the engine holds it and checks it before any player breaks or
places in its area, so nothing waits on your mod. What a rule leaves unsaid is nobody's: a guard
with only `place: "anyone"` lets anyone place there and no one break. Guards from every mod are
checked, and any one refusing stops the action. They apply to players; your own `set` and `fill`
aren't guarded.

A block's own [handlers](/docs/mods/api/content#behaviour-belongs-to-the-block) decide what
happens to that block anywhere; a guard decides what happens anywhere in its area, to any block.

### Prompts

```ts
interface PromptOpts {
    text: string          // "Open the door"
    cost?: string         // "750", shown beside it
    hold?: number         // s the key is held; 0 is a press
}

interface Prompt {
    remove(): void
    // not yet: set(opts), and for(player, opts) to show one player something different
}
```

```ts check
const doorway = { min: [10, 60, 4], max: [12, 63, 5] } as const
const door = world.prompt(doorway, { text: "Open the door", cost: "750", hold: 0.5 },
    player => {
        if (points.of(player) < 750) throw new Refused("Not enough points.")
        points.spend(player, 750)
        world.fill(doorway, "core:air")
        door.remove()
    })
```

A prompt is something to do at a place. When a player in reach looks at its area, the game shows
"Hold F: Open the door · 750", and pressing F starts the hold: still looking at it after `hold`
seconds, your function is called once. Looking away lets go. The game draws it and times the hold,
so it's the same for every mod and for agents, which see it as data. Throwing `Refused` shows them
the reason. The cost is only shown: taking it is your mod's.

### Structures

```ts check
// a Holdout map: copied once from where it was built, kept, and laid down for each match
const map = world.copy({ min: [0, 60, 0], max: [60, 80, 60] })
await mod.store.set("map", map)

const kept = await mod.store.get("map")
if (kept) world.paste(kept, [400, 60, 0])
```

A structure is a build as data: its size, its blocks by name, and each cell packed. It's plain
data, so a store keeps it, and a map, an arena's reset or a prefab is a structure kept. It holds
blocks and which way they face; not the matter in them, nor what stands there. `air: "keep"` pastes
round what's already there. An area is at most 64³, so a bigger map is copied in pieces.

## matter

What the blocks are doing: how hot, and what's in them.

```ts
interface WorldMatter {
    temperature(pos: Vec3): number          // K

    // Add heat (positive) or take it away (negative), in joules.
    heat(pos: Vec3, joules: number): void

    // Set a temperature outright (0–4000 K), whatever it takes. Doesn't conserve.
    setTemperature(pos: Vec3, kelvin: number): void

    // Light it, if there's anything to burn and air to burn it in.
    ignite(pos: Vec3): void

    // Add matter to a block's open space, kg, at a temperature (default 293 K). Doesn't conserve.
    // Throws SUBSTANCE_UNKNOWN.
    put(pos: Vec3, substance: string, kg: number, e?: { kelvin?: number }): void
}
```

*Not yet:* `pressure`, `contents`, `take`, `release` (an explosion) and `on(reaction)`.

You never move water or spread fire: the engine does, because it's simulating them. You add
heat or matter and react to what the universe does with it.

```ts check
// a brazier lit when the round starts
world.matter.put(brazier, "methane", 0.2)
world.matter.ignite(brazier)
```

## weather

```ts
interface WeatherReading {
    temperature: number            // K
    humidity: number               // 0–1
    precipitation: number          // mm/h
    snow: boolean
    wind: [number, number]         // m/s, east and north
    pressure: number               // Pa
}
```

`world.weather.at(pos)` is the weather there now, as the sky is drawing it; null on a world with
no weather (a flat test world). Long-run climate, what a place is like over a year, isn't wired yet.

## sound

`world.sound("holdout:door", pos)` plays a mod's sound from a place: a file in that mod's
`assets/sounds/` (`door.ogg`), sent to players with its content. `gain` (default 1) and `distance`
(m it carries, default 32, at most 128) are optional. A name with no file throws ASSET_MISSING.

## bodies

Creatures: one of a species a mod declared (`content.creatures.create`), standing in the world and
walked by the engine. Left free it's itself: it wanders, and does what its temper says. Given a goal
it chases, goes or holds, finding its way round what it can't break, and breaking what it can if told.

```ts
interface Bodies {
    // One of a species, with genes of its own over the species' (kept to each gene's range), and
    // `hp`, its health when full, over what its size gives: a boss (1–65535; a player has 20).
    // Throws SPECIES_UNKNOWN, NOT_MADE.
    spawn(species: BlockName, pos: Vec3, e?: { genes?: Record<string, number>; hp?: number; seed?: number }): Body   // seed: the same one of them each time
    near(pos: Vec3, radius: number): readonly Body[]   // radius at most 128 m
    on(event: "hurt" | "died" | "broke", fn): Disposer  // any body's
}

interface Body {
    readonly id: number             // the same body each time it's found
    readonly species: BlockName
    readonly alive: boolean         // false once it died or was removed: its verbs throw BODY_GONE
    readonly position: Vec3
    readonly velocity: Vec3         // m/s
    readonly hp: number
    readonly hpMax: number          // by its size, or the `hp` it was spawned with
    genes(): Record<string, number>

    chase(player: Player, e?: { breaks?: boolean; pace?: number }): void   // pace: of its top speed, default 0.9; a walk's about 0.15
    go(pos: Vec3, e?: { breaks?: boolean; pace?: number }): void
    hold(): void
    free(): void                    // its own again
    hurt(amount: number, e?: { by?: Player }): void   // negative heals
    remove(): void

    on(event: "hurt", fn: (e: { body, hp, damage, player? }) => void): Disposer
    on(event: "died", fn: (e: { body, player? }) => void): Disposer
    on(event: "broke", fn: (e: { body, pos, block }) => void): Disposer   // a block it broke in its way
}
```

```ts check
// a round of Holdout: the walking dead come for the nearest player, through the boards
const zombie = world.bodies.spawn("holdout:walker", gate, { genes: { build: 0.8 } })
zombie.chase(nearest, { breaks: true })
zombie.on("died", ({ player }) => player && points.add(player, 60))
```

*Not yet:* bodies that aren't creatures (a crate, a cart, a built machine), `push`, `freeze`,
`mass`, sensors and controls, and players in bodies. The rest of this section is where that's going.

### Wild, or your own

Creatures are found wild about players, by their species' lands and the dark. A game whose creatures are its
own turns that off at load: `game.worlds.wild(false)`. Those already about stay.

### Bodies and players

A **player** is someone connected: an account, and a client. A **body** is the thing in the world.
A player is always in one body, `player.body`, but a body doesn't need a player.

```ts
// a lab: twenty bodies, waiting for twenty agents
const seats = range(20).map(i => world.bodies.spawn("core:humanoid", [i * 4, 64, 0], {
    sensors: ["sight", "imu"],
}))

game.players.on("join", player => {
    const seat = seats.find(b => !b.player)
    if (seat) player.control(seat)
})
```

So one shape covers a lot. A server spawns bodies and drives them itself, with the same
[controls](/docs/mods/api/client/player#controls) an agent gets: that's an NPC, or a test walking
through your mod. An agent joins and takes one over. A player climbs into a rover, or a spectator
into a camera drone, by changing body. Creatures, when they come, will be bodies driven by a brain.

## calendar

```ts
interface Calendar {
    // The time at a place on this world. Throws WRONG_WORLD for a place on another.
    at(pos: Vec3): CalendarReading
    on(moment: Moment, fn: (e: { world: World }) => void): Disposer   // not wired yet
}

type Moment = "dawn" | "noon" | "dusk" | "midnight"

interface CalendarReading {
    readonly year: number           // this world's own, from 1: one orbit
    readonly day: number            // of the year, from 1
    readonly hour: number           // 0–24, local
    readonly season: "spring" | "summer" | "autumn" | "winter"   // here: the south's are the north's, half a year on
    readonly daylight: number       // 0–1: the share of today the sun is up here
    readonly dayLength: number | null   // game seconds in one of this world's days; null where the sun never moves

    // Game seconds until the next moment, or hour, here. null if it won't come (no dawn in a
    // polar summer). Now counts as a day away.
    until(when: Moment | number): number | null
}
```

Days and years are this planet's own: its day is one turn, its year one orbit. Two worlds in one
universe can have days of different lengths, which is why days live here and not on
`game.time`.

Everything about the time of day is a place's, not a world's: it's noon on one side and midnight
on the other, and summer in the north is winter in the south. So the calendar is read *at* a
place, and the reading is what was true there when it was read.

```ts check
const now = player.world.calendar.at(player.position)
await game.time.skip({ seconds: now.until("dawn") ?? 0 })   // their dawn: night where they stand
```

## Events

```ts
interface WorldEvents {
    placed: { world: World; pos: Vec3; block: BlockType; player?: Player }
    broken: { world: World; pos: Vec3; block: BlockType; player?: Player }
}
```

*Not yet:* `used`, and `arrived` and `left` (a player landing on a world, or going from it).

Observers, after the fact: they can't refuse. The engine sends an event only while some mod
listens to it, so a world nobody watches costs nothing. To decide whether something happens to your own
block, use its [handlers](/docs/mods/api/content#behaviour-belongs-to-the-block).

There's no tick event, on purpose. A mod that did something every tick would be doing the
engine's work again, slower. Subscribe to what you care about, or use `game.time.every` with a real
interval.
