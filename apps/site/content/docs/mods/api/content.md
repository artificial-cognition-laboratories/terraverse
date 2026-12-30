---
title: content
description: "What things are. Blocks, items, substances, mixtures, reactions and biomes, declared while the mod loads and sealed once every mod has. Everything physical is derived from matter."
---

# content

What things are. Declared while your mod loads, sealed once every mod has, and the names every
world is saved in.

```ts
interface ContentApi {
    readonly blocks: Blocks
    readonly substances: Substances
    readonly mixtures: Mixtures
    readonly reactions: Reactions
    readonly structures: Structures   // builds, from assets/structures. not yet: use world.copy
    readonly bodies: BodyKinds        // what can be spawned as a body. not designed yet
    readonly items: Items
    readonly biomes: Biomes           // not designed yet
}
```

Every `create` throws `CONTENT_SEALED` once loading is over, and `NAME_NOT_YOURS` for a name
without your prefix. Every `get` throws on a name that doesn't exist, rather than returning
nothing.

## blocks

```ts
interface Blocks {
    // Declare a block. Load only.
    // Throws NAME_TAKEN, MATTER_UNKNOWN, ASSET_MISSING.
    create(name: OwnName, def: BlockDef): BlockType

    // One by name. Throws BLOCK_UNKNOWN.
    get(name: BlockName): BlockType

    // Every block: the engine's, then each mod's, in load order.
    list(): readonly BlockType[]
}

interface BlockDef {
    matter: SubstanceName | MixtureName   // what it's made of. everything physical follows
    share?: number                        // 0–1: how much of the block is matter. default 1
    texture: Faces | { lower: Faces; upper: Faces }   // a block two tall: each half's
    sounds?: { place?: SoundName; break?: SoundName; step?: SoundName }
    charge?: { joules: number }           // an explosive: what it releases when set off (see items, arms)
    light?: number                        // 0–14: how bright it shines (14 is the sun's). default 0
    box?: Box | Box[] | { floor: Box; wall: Box; ceiling?: Box }   // its shape when it isn't a cube
    solid?: boolean                       // false: walked through, as a torch. default true
    icon?: TextureName                    // shown in the inventory and held, for a block that isn't a cube
    swings?: boolean | "flat"             // a door: used (F), it turns a quarter about its box's left end; "flat": a trapdoor
    height?: 1 | 2                        // two tall: it takes the block above too, and goes whole
    tags?: readonly string[]              // what it is among others ("planks"): a recipe takes any with a tag
    on?: BlockHandlers
}

type Faces = TextureName | { top?: TextureName; bottom?: TextureName; sides: TextureName }

// [x1, y1, z1, x2, y2, z2] in sixteenths of a block, each 0–16. Each face shows the part of its
// texture the box covers. { floor, wall, ceiling } is mounted: it's put on a floor, against a wall
// (drawn against the wall at x = 0) or under a ceiling (default: the floor's upside down), facing
// what it was put on, and comes off as an item when that goes.
type Box = readonly [number, number, number, number, number, number]

interface BlockHandlers {
    // Each runs before the action. Return, and it happens; throw Refused, and it doesn't.
    use?(e: BlockEvent & { player: Player }): void | Promise<void>
    place?(e: BlockEvent & { player: Player }): void
    break?(e: BlockEvent & { player: Player }): void
}

interface BlockEvent {
    world: World
    pos: Vec3
    block: BlockType
}
```

### Say what it is

```ts check
content.blocks.create("kilns:granite_brick", {
    matter: "granite",
    texture: "granite_brick.png",
})
```

A block's physics come from its matter, never from numbers you set. The brick weighs what a
cubic metre of granite weighs, breaks as granite breaks, conducts heat as granite does and
melts where granite melts. There's no `hardness` or `weight` to set, so there's none to get
wrong, and a better granite in a later engine makes your brick better too.

`share` is for blocks that are mostly air: a block of leaves is about `0.05` wood, so it weighs
and burns like 5% of a cubic metre of wood.

### What it can work out

```ts
interface BlockType {
    readonly name: BlockName
    readonly matter: Substance | Mixture
    readonly share: number
    readonly mass: number           // kg in one block: density × share
    readonly melts: number | null   // K, where its matter starts to melt; null if it doesn't
}
```

### Blocks from a shape

Furniture, stations, anything solid that isn't a cube: give a [shape](/docs/mods/api/shape) instead of a texture
and box. It's drawn as its shape at the world's grain, within its metre cube (every part 0–16 each way), its
front (+z, toward you) turned to whoever places it. It's selected and bumped into by the box round what's filled,
and its icon is drawn from it.

```ts check
const oak = art.material({ matter: "wood", base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"] })
const stool = shape.union(
    shape.box({ at: [8, 9, 8], size: [10, 2, 10], material: oak }),     // the seat
    ...[[4, 4], [12, 4], [4, 12], [12, 12]].map(([x, z]) =>
        shape.box({ at: [x!, 4, z!], size: [2, 8, 2], material: oak })), // the legs
)
content.blocks.create("kilns:stool", { matter: "wood", share: 0.2, shape: stool })
```

A shaped block can also work (sprint 201). Each is one field, and the engine does the rest:

| Field | What it does |
|---|---|
| `opens: Shape` | Used (F), it's drawn as this instead (a gate swung open, shutters folded back), and back again. `away: true` turns it to open away from whoever opens it |
| `swings: "flat"` | A trapdoor: used, it flips up about its back edge. Put on the top half of a face, it lies at the top of its block |
| `storage: { slots }` | A store: used, its slots (1–108) open beside the player's. Kept with the block; broken, what's in it falls out |
| `size: [x, y, z]` | Bigger than a block (a bed's `[1, 1, 2]`, a wardrobe's `[1, 2, 1]`): drawn in sixteenths across all of it, placed whole where there's room, broken whole from any of its blocks |
| `mount: "wall" \| "ceiling"` | Goes only against a wall, its back (z 0) to it, or only under a ceiling |
| `connects: { to, side? }` | Joins its neighbours: one of group `to`, or a solid block. `side` is the arm drawn toward each, reaching to z 0 as drawn (a fence's rails); a gate gives no side, and fences join it |
| `seat: { height }` | Sat on with F, facing its front, its seat `height` sixteenths up; F or Space gets up |
| `bed: true` | Lain in with F: its sleeper wakes there after dying, and when everyone's asleep at night it's morning |
| `climbable: true` | A ladder: walked into, or Space held, a body goes up it |

```ts check
const oak = art.material({ matter: "wood", base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"] })
content.blocks.create("kilns:chest", { matter: "wood", storage: { slots: 27 }, tags: ["chest"],
    shape: shape.box({ at: [8, 6, 8], size: [14, 12, 12], material: oak }) })
content.blocks.create("kilns:bench_seat", { matter: "wood", size: [2, 1, 1], seat: { height: 8 },
    shape: shape.box({ at: [16, 7, 8], size: [30, 2, 8], material: oak }) })
```

### Stations

`station: "crafting"` makes a block a crafting bench: used (F), it opens the whole 3 × 3 crafting grid
(the inventory has its own 2 × 2). Walk away and it closes, and what was in the grid goes back to the player.

`station: "kiln"` or `"furnace"` makes an oven: used, it opens a slot for what's fired, one for its fuel and one for
what it makes. Its fuel burns piece by piece and what's in it fires for its recipe's seconds
([recipes](#recipes)); it carries on while no one's looking.

```ts check
const oak = art.material({ matter: "wood", base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"] })
content.blocks.create("kilns:bench", { matter: "wood", share: 0.3, station: "crafting",
    shape: shape.box({ at: [8, 7, 8], size: [16, 14, 12], material: oak }) })
```

### Doors

```ts check
content.blocks.create("kilns:door", {
    matter: "wood",
    share: 0.8,
    texture: { lower: "door_lower.png", upper: "door_upper.png" },
    icon: "door.png",
    box: [0, 0, 0, 16, 16, 3],
    swings: true,
    height: 2,
})
```

A door is a box along one edge of its block, drawn as it faces +z, that `swings`: used (F), it
turns a quarter about the left end of its box, so it lies along the edge beside, and turns back
the next time. Placed, it faces whoever placed it, and is hinged at whichever side of its middle
they aimed: the right-hinged one is its mirror image, so a handle drawn on the right of the texture
stays opposite the hinge. Right-clicking always builds against it.

`height: 2` makes it two blocks tall: it needs room above it, and breaking either half breaks the
whole, which gives back one door. Each half has its own texture.

### Behaviour belongs to the block

*Not yet:* a block's own `on` handlers. Today a mod reacts to blocks through the world (`world.on("placed" | "broken")`) and offers what's done at one with a [prompt](/docs/mods/api/game/worlds#prompts).

```ts
content.blocks.create("kilns:kiln", {
    matter: "kilns:fireclay",
    texture: "kiln.png",
    on: {
        use({ player, world, pos }) {
            if (world.matter.temperature(pos) > 600) throw new Refused("Too hot to open.")
            player.ui.open("kilns:kiln", kiln(world, pos))
        },
    },
})
```

What a block does when it's used, placed or broken is part of what it is, so it's declared with
it. To watch blocks you didn't make, say every `core:` block broken in a world, use
[universe](/docs/mods/api/game/worlds#events).

## Recipes

What's made in the crafting grid, as Minecraft's: put things in, take what they make out. A pattern goes
anywhere in the grid; each letter is a slot, a space an empty one, and the key says what each letter is. A
pattern that fits in 2 × 2 is made in the inventory too; a bigger one only at a bench. A shapeless recipe takes
its things in any slots. Recipes may name any mod's things; every name must be a thing there is when the world
starts. What a recipe takes may be any thing with a tag, `"tag:planks"`. Two recipes taking the same things in the
same pattern are refused when the world starts: the grid could make only one.

```ts check
content.recipes.create({ makes: "kilns:bench", pattern: ["pp", "pp"], key: { p: "tag:planks" } })
content.recipes.create({ makes: "materials:oak_planks", count: 4, from: ["core:log"] })
```

What's made with a tool says so: `with` goes in the grid beside the rest, and is kept, worn by a use.

```ts check
content.recipes.create({ makes: "core:gravel", from: ["materials:cobble"], with: ["tag:hammer"] })
```

What a kiln or a furnace makes is a firing: a thing put in it, fired for its seconds while its fuel burns. Fuels say
how long a piece burns.

```ts check
content.recipes.fire({ from: "core:ore_iron", makes: "kilns:iron_ingot", seconds: 10, at: "furnace" })
content.recipes.fuel({ from: "tag:log", seconds: 15 })
```

## things, styles, prefabs and scenes

`content.things.create(name, { cells })` declares something made of blocks, placed whole in a scene;
`content.scenes.create(name, { ground, clear, walk, layout })` declares a map, built in any world by
`world.scenes.place(name, at)`. `content.styles.create(name, def)` declares how buildings are built, and
`content.prefabs.create(name, { build })` a piece placed many times, turned. All are known only to the runtime: the engine sees the blocks they lay. See
[scenes](/docs/mods/api/game/scenes).

## films

`content.films.create(name, { set, shots, cut, music, fade })` declares a trailer, a photo's set-up or a cutscene:
see [films](/docs/mods/api/game/films).

## parts and machines

A part is a thing made whole, and an item too. A machine is parts joined: it's in the creative
menu under Vehicles, and placing it stands it on the ground, facing your way.

```ts check
const wheel = content.parts.create("karts:wheel", { shape: wheelShape, mass: 16 })
const engine = content.parts.create("karts:engine", { shape: engineShape, mass: 95, engine: { kW: 45, rpm: 7000, gears: [40, 70, 105, 140] } })

content.machines.create("karts:kart", {
    parts: {
        frame: { part: frame },                       // the first is the root
        engine: { part: engine, at: [8, 7, 0] },      // whole sixteenths of a metre
        hub: { part: hub, at: [38, 6, 8] },
        wheel: { part: wheel, at: [38, 6, 12] },
    },
    joints: [
        { from: "frame", to: "engine", joint: "fixed" },
        { from: "frame", to: "hub", joint: "sprung", spring: { travel: "medium", firmness: "medium" } },
        { from: "hub", to: "wheel", joint: "steered" },
    ],
})
```

In a part's shape x is ahead, y up and z to its right. Its `mass` is stated, and its materials
share it out, so where it's heavy follows from what it's made of. `seat` is where its driver
sits. A joint is `fixed`, `free`, `hinge`, `steered`, `driven`, `steered-driven`, `sprung` or
`control`, at the joined part's origin and about z unless `at` and `axis` say otherwise. A part can't be
sculpted or hollowed. Every part must be joined to the root, and a mistake is refused at load, naming the field.

### Flying machines

Nothing is a wing by name: what lifts is the shape. A thin part with its chord along the machine's
front is read as a wing where it is, its slope, camber and thickness taken off its cells, its span
across everything it's joined through (a fuselage) to its other tip. A tail behind is a wing of
its own. Lift and drag act where they arise, so a machine flies straight only with its mass ahead
of its lift, which the workbench marks.

```ts
const prop = content.parts.create("planes:prop", { shape: propShape, mass: 18, propeller: true })

// in the machine's joints: an aileron on the left wing's back edge, hinged along the span
{ from: "wing", to: "aileronL", joint: "control", axis: "z", control: { by: "roll", degrees: 15 } },
{ from: "wing", to: "aileronR", joint: "control", axis: "z", control: { by: "roll", degrees: -15 } },
{ from: "tail", to: "elevator", joint: "control", axis: "z", control: { by: "pitch", degrees: 20 } },
{ from: "tail", to: "rudder", joint: "control", axis: "y", control: { by: "yaw", degrees: 25 } },
```

A `propeller` is turned by the machine's engines instead of its wheels: it pulls ahead hardest
standing, less the faster it goes, by how wide it is and how dense the air, so it does nothing on
an airless moon. A `jet` (`jet: { kN: 26 }`) needs no engine: it pushes ahead by itself, about as
hard at any pace, less in thinner air, and it spools up and down over a few seconds, so the
throttle leads it. A `control` joint is held where the pilot puts it: its back edge goes `degrees`
down (a fin's to the right) with the stick pushed, to the right, or the right pedal pressed. The
pilot flies with W/S (the stick pushed and pulled), A/D (rolled), `[` and `]` (the pedals), Shift
and Ctrl (the throttle, which stays where it's left) and Space (the wheels' brakes).

## plants

A plant species: what a world's generator grows. It's a lineage, the floragen lab's way of writing a plant down
(what kind it grows as, every gene, how much cold, drought, shade and wet it stands, its colours), and the game's
own come from the lab: a favourite's *Add to game* writes one. Declare it, and every world running your mod grows it
wherever the climate, the water and the light suit it, in clumps, with a few kin of its own beside it that differ a
little from planet to planet.

```ts check
import species from "./species.json"

for (const [name, def] of Object.entries(species.species)) {
    content.plants.create(`orchard:${name}`, def as PlantDef)
}
```

A species that isn't whole (a gene out of its range, a kind that doesn't exist, a colour that isn't `#rrggbb`) stops
the world starting, saying which and why. A world keeps each species in a slot of its own, so adding one, or taking
your mod away, moves no other's plants: one that's gone leaves what grew of it as it was, and comes back as itself.
An admin's `/plant orchard:pear` grows one a few steps ahead, as the land there would.

## creatures

A creature species: what an egg hatches. It's a specimen, the faunagen lab's way of writing a creature down (its
body plan, every gene, its coat's colours), and the game's own come from the lab. Declare one, and the game gives it
an egg (`<name>_egg`, in the creative inventory's nature): placed on the ground, it hatches one, a little different
from the species each time, which wanders, and runs from what hurts it.

```ts check
import table from "./creatures.json"

for (const [name, def] of Object.entries(table.creatures)) {
    content.creatures.create(`zoo:${name}`, def as CreatureDef)
}
```

A species that isn't whole (a gene missing or out of its range, a plan that doesn't exist, a colour that isn't
`#rrggbb`) stops the world starting, saying which and why. A creature in a world whose species is gone goes.

Its `temper` says how it meets a player: `"calm"` carries on whatever happens, `"shy"` (the default) runs from
what hurts it, and `"hostile"` goes after a player it sees within 16 m, at its own pace (a lurching zombie slowly),
and strikes them in reach, knocking them back; hurt, it turns on whoever hurt it. A `"biped"` (two legs, upright,
with arms) raises its arms and brings them down; others lunge. `"defensive"` wanders like a shy one, but
hurt, it turns on whoever hurt it (a boar, a bear).

Its `drops` are what it leaves where it dies: `[{ item: "zoo:hide", count: [1, 3] }, { item: "zoo:horn", chance: 0.2 }]`,
one of each always unless said. One your mod spawned leaves nothing: what a kill gives in your game is yours to say.
Killed with a knife, it leaves the most of each. A `fleece`, `{ item: "zoo:wool", count: [2, 4], days: 2 }`, is what
shears take off it alive, grown back in that many of the world's days.

Its `lives` fills the world with it: `{ biomes: ["forest", "taiga"], group: [2, 4] }` brings two to four, now and
then, to forest and taiga a little way off from a player, in the light; `{ dark: true }` brings it anywhere dark (at
night, and in caves). About ten at most come near each player, and one found wild goes once no one's within 96 m.
Left out, it comes only from its egg.

## substances

```ts
interface Substances {
    // The matter's table, once the universe runs. get throws SUBSTANCE_UNKNOWN.
    get(id: string): Substance
    list(): readonly Substance[]
    // Declare a pure substance. Load only. Not yet.
    create(name: SubstanceName, def: SubstanceDef): Substance
}

interface Substance {
    readonly id: string                            // "carbon_dioxide"
    readonly name: string                          // "Carbon dioxide"
    readonly formula: string                       // "CO₂"
    readonly molarMass: number                     // g/mol
    readonly boil: number | null                   // K at one atmosphere; null if it doesn't boil there
    readonly density: number                       // kg/m³, as a solid
    readonly heatCapacity: number                  // J/(kg·K)
}
```

*Not yet:* `create`, a substance's composition, melting point and conductivities, and `phase`.

`SubstanceDef` takes the measured data the engine already uses for its own: composition, triple
and critical points, heats of fusion and vaporisation, densities, conductivities, viscosity,
heat capacity. Everything else is derived from those, so a substance you add melts, boils,
flows and burns by the same rules as water.

## mixtures

```ts
*Mixtures and reactions are not yet: as designed.*

```ts
interface Mixtures {
    // Declare a mixture of substances or other mixtures, by mass fraction. Fractions sum to 1.
    create(name: OwnName, def: { parts: Record<SubstanceName | MixtureName, number>; title: string }): Mixture
    get(name: MixtureName): Mixture
}
```

Rock, soil, clay, bronze. A mixture's properties follow from its parts: granite is 30% silica,
55% feldspar and 15% mica, and it's as dense and as hard to melt as that makes it.

```ts
content.mixtures.create("kilns:fireclay", {
    title: "Fireclay",
    parts: { kaolinite: 0.7, silica: 0.25, water: 0.05 },
})
```

## reactions

```ts
interface Reactions {
    // Declare a reaction. Load only.
    // Throws REACTION_UNBALANCED if the elements don't balance.
    create(name: OwnName, def: ReactionDef): Reaction
    get(name: ReactionName): Reaction
}

interface ReactionDef {
    title: string
    reactants: Record<SubstanceName, number>   // moles
    products: Record<SubstanceName, number>
    activation: number                         // kJ/mol
    factor: number                             // Arrhenius pre-factor, 1/s
    on?: { reacted?(e: { world: World; pos: Vec3 }): void }   // it happened, in any world
}
```

The heat a reaction gives off or takes in comes from its substances' thermodynamic data, not
from you, and how fast it runs comes from the temperature where it happens. As with blocks, what
should follow from your own reaction is declared with it, and fires in whichever world it
happens. A reaction that
doesn't balance by element is refused at load, naming the element.

## structures

```ts
interface Structures {
    // A build saved as a file in assets/structures/, by its name. Throws STRUCTURE_UNKNOWN.
    get(name: StructureName): Structure
    list(): readonly StructureName[]
}
```

A build as data, made in a world with [world.copy](/docs/mods/api/game/worlds#structures) and
shipped with your mod. Arenas, ruins, starting bases. Pasting one is
`world.paste("arenas:colosseum", at)`.

*Not yet:* shipping one. Today a structure is what `world.copy` gives, kept in a store.

## bodies

*Today a body is a creature (`content.creatures`), spawned with
[world.bodies](/docs/mods/api/game/worlds#bodies).* As designed, not yet:

Kinds of body that can be spawned: `core:humanoid`, a crate, a machine built in the workshop.
What a kind declares, its shape, its matter, its joints, what it can sense and whether it can act,
is not designed yet: it comes with machines.

## items

Hand-sized things: an axe, a chisel, a nail. If it fits in a hand it's an item; anything bigger is
built from blocks and parts.

```ts
interface Items {
    // Declare one. Load only.
    // Throws NAME_TAKEN, NAME_NOT_YOURS, ASSET_MISSING.
    create(name: OwnName, def: ItemDef): ItemType
}

interface ItemDef {
    description?: string   // what players see it called. default: from its name
    shape?: Shape          // what it is, solid: its icon is drawn from it
    grain?: 16 | 32 | 64 | 128   // how finely it's drawn in the hand, cells a metre. default 16; 128 for a gun
    hold?: { carry: "pistol" | "long"; grip: ShapeVec; support?: ShapeVec; sight?: number }   // a gun brought up to the eye: where each hand goes, how high its sights are, in its shape's sixteenths
    icon?: Texture         // a picture of your own instead. default: art.icon(shape)
    tool?: boolean         // held one at a time, listed with the tools. default false, true with a form
    form?: ToolForm        // the hand tool or weapon it is: "axe", "spear" (all of them below)
    of?: GearMaterialId    // what the form's made of: "flint", "bronze". default steel
    gun?: GunDef           // arms: one of these at most, and not with a form
    moving?: Partial<Record<MovingPart, MovingDef>>   // a gun's parts that move; `shape` is then what doesn't
    grenade?: GrenadeDef
    detonator?: { range: number }   // m: it sets off the charges its holder placed within this
    spout?: SpoutDef       // pours a stream of matter while the dig button's held
}

interface SpoutDef {
    matter: string         // a substance or a rock: "water"; "basalt", hot, is lava
    kelvin?: number        // K it pours at. default 293
    rate: number           // drops a second
    litres: number         // in each drop
    speed: number          // m/s each leaves at
    spread?: number        // degrees each strays at most. default 0
    tank: number           // litres it holds
    effect?: EffectName    // each drop's, from the muzzle along its arc
}

interface ShotDef {
    speed: number          // m/s leaving the muzzle
    grams: number          // the bullet's mass
    mm: number             // its diameter: how much the air slows it
}

interface GunDef extends ShotDef {
    round: ItemName        // what it's loaded with, carried in the inventory
    action?: "single" | "bolt" | "lever" | "pump" | "revolver" | "semi" | "burst" | "auto" | "draw"   // how it works. default "semi"
    rate: number           // shots a second at most
    kg: number             // what it weighs: its recoil is its round's momentum over this
    burst?: number         // shots a press fires, for a burst. default 3
    pellets?: number       // shots each fire: a shotgun's. default 1
    spread?: number        // degrees they stray, aimed and still. default 0
    magazine?: number      // rounds it holds
    reload?: number        // s to load it, or each round of it
    loads?: "whole" | "each"   // a magazine changed, or a round at a time, which firing breaks off. default "whole"
    zoom?: number          // how much nearer things are down its sights. default 1.33; from 3, a scope
    spin?: number          // s its barrels take to come up to speed. default 0
    draw?: number          // a bow's: s to draw it all the way
    bursts?: BurstDef      // what it fires goes off where it lands: a rocket
    sticks?: boolean       // what it fires is left where it lands: an arrow
    recoilless?: boolean   // its momentum leaves behind it. default false
    sound?: string         // what it sounds like firing: one of a mod's sounds ("arms:m1911"). silent without
    reloadSound?: string   // what it sounds like loading. silent without
    effects?: { muzzle?: EffectName; tracer?: EffectName; impact?: EffectName }   // its flash at the muzzle in the hand, each shot's tracer flown to where it lands, and the hit there
}

type MovingPart = "slide" | "bolt" | "pump" | "lever" | "hammer" | "cylinder" | "magazine" | "barrel" | "spinner" | "string" | "round"

interface MovingDef {
    shape: Shape           // the part, where it sits at rest
    by?: ShapeVec          // how far it slides, all the way
    about?: ShapeVec       // what it turns about
    turn?: number | [number, number, number]   // and how far: degrees
}

interface BurstDef {
    joules?: number        // what it releases. 4.2 MJ is a kilogram of TNT. default 0
    fragments?: number     // its casing, flown out as shots. default 0
    fragment?: ShotDef
    cone?: number          // degrees off the way it faces they fly: a charge that's aimed. default 180, every way
    fire?: number          // m round it set alight. default 0
    effect?: EffectName    // played there in place of its plain fireball
    sound?: string         // what it sounds like. silent without
}

interface GrenadeDef extends BurstDef {
    fuse: number           // s from thrown to going off
    throw: number          // m/s it leaves the hand at
    strikes?: boolean      // it goes off on the first thing it touches. default false
}
```

Give it a [shape](/docs/mods/api/shape), and its icon follows, drawn by [art](/docs/mods/api/art#icons):

```ts check
content.items.create("tools:bronze_pickaxe", { shape: pickaxe })
```

An item needs a shape, an icon or both. For now an item exists, shows and stacks, and is held as
its shape. Coming from the same shape: the item on the ground, and its mass, each part's volume by
its substance's density.

An item is a form in a material. Give it a `form` and it does what that form does, whatever it's
made of: an axe chops a standing tree down and cuts logs into planks and beams, a saw cuts logs,
a shovel digs loose ground. A flint axe and an iron one fell the same tree:

```ts check
content.items.create("tools:iron_axe", { description: "Iron axe", shape: axe, form: "axe", of: "iron" })
```

How well it does it follows from what it's `of`, and is never written: its hardness, toughness and
weight give how fast it works, how fast it swings and the harm it does, against the same form in
steel. A material a form couldn't be made of is refused, so there's no obsidian pickaxe.
`content.materials` has them all, while mods load too, and `art.of` how each looks, so one design
makes a tool in everything it could be:

```ts check
for (const m of content.materials.for("axe")) {
    const head = shape.box({ at: [6, 13, 8], size: [5, 4, 2], material: art.of(m.id) })
    content.items.create(`tools:${m.id}_axe`, { description: `${m.name} axe`, shape: head, form: "axe", of: m.id })
}
```

It gives what a tool lasts and what it digs too. Rock has a grade by its strength: soft (chalk, shale), firm
(limestone, sandstone), hard (granite, basalt), and past that, metal. A head bites up to its own: bone the soft, stone
and copper the firm, iron and bronze the hard, steel anything. Rock a grade harder still gives way, two and a half times
slower and three times the wear. A tool worn right through breaks; two worn of a kind, put in the grid, make one better.

The forms to work with are `axe`, `saw`, `pickaxe`, `shovel`, `hoe`, `hammer`, `chisel`, `knife`, `sickle`, `scythe` and
`shears`; to fight with, `club`, `mace`, `warhammer`, `battleaxe`, `dagger`, `shortsword`, `longsword`, `sabre`, `rapier`,
`greatsword`, `spear`, `halberd`, `machete`, `bat` and `crowbar`. A sickle and a scythe mow what's ripe or wild about where
they cut. Each item of a form has its tag (`"tag:hammer"`), which is how a recipe asks for one.

### Fighting by hand

How a weapon fights is its form's, too, and what it weighs its material's:

- **Reach and sweep.** A spear strikes from five and a half blocks, a dagger from three. A greatsword or a battleaxe takes what's beside
  its mark as well, for less.
- **Where it lands.** The head's half as much again, the legs less.
- **Critical blows.** One in twenty for most, one in four for a dagger: three quarters as much again. `player.stats.set`'s
  `crit` adds to both.
- **Weight.** A heavy weapon shoves what it hits, and a blunt one leaves it reeling.
- **Guarding.** Hold the place button to raise a weapon that guards. It takes its share of a blow by hand from the front,
  and all of one it was raised just in time for (a quarter of a second), which staggers a creature that struck it. Shots go by it.

### Worn

An item with a `wear` goes in that slot of what a player wears: `head`, `chest`, `legs`, `feet` or `hands`. Give it
`fitted`, a shape for each bone it's on, and everyone sees it on them, moving as they do:

```ts check
const steel = art.of("steel", { fleck: 0.2 })
content.items.create("armour:steel_boots", {
    wear: "feet",
    under: art.of("wool"),
    fitted: { shin: shape.box({ at: [0.25, -4, 0], size: [4.5, 4, 5], bevel: 0.3, material: steel }) },
})
```

Each is drawn in its bone's own frame, in sixteenths: the joint at 0, y up, z ahead of the wearer, x to the right of
someone facing them. The body inside is boxes, so armour's drawn a little proud of these:

| Bone | Size | From its joint |
|---|---|---|
| `head` | 8 × 8 × 8 | up |
| `chest` | 8 × 8 × 4 | up |
| `hips` | 8 × 4 × 4 | up |
| `upperArm`, `forearm`, `hand` | 4 across | down 4.8, 4 and 2 |
| `thigh`, `shin` | 4 across | down 6 each, the shin to the sole |

There are two of each arm and leg bone: draw the one on the right as you face them, x away from the body, and the other is
its mirror. A piece doesn't stretch, so a joint opens as it bends: `under`, a material, is what the body is beneath each bone
it's on (padding, a sleeve), in place of its shirt. A head keeps its face. Its icon is all of it together. `terra art render` draws it on a figure, in `worn.png`. Unless it's armour (below), what it does is your
game's: `players.on("wear")` says what's worn as it changes.

Say how it's made (`armour`) and what it's `of`, and it's armour: what it turns aside, what it weighs and how long it lasts
follow, as a tool's do from its form.

```ts
for (const m of content.materials.for("mail")) {
    content.items.create(`yourmod:${m.id}_shirt`, {
        wear: "chest",
        armour: "mail",
        of: m.id,
        shape: shape.box({ at: [8, 8, 8], size: [9, 9, 5], material: art.of(m.id) }),
    })
}
```

It's `padded`, `leather`, `scale`, `mail`, `plate` or `modern`. A blow cuts, pierces or batters, and each is turned aside by its
own share: mail stops a sword and not a mace. A suit's weight slows its wearer, and each piece is worn by the blows that land on it.

### Arms

The numbers are the mod's, what they do the engine's. A gun fires with the dig button and loads with
R from the rounds carried; each shot is flown through the air, slowed by drag, pulled down, and does
harm by the energy it still carries when it lands. A grenade is thrown with the dig button. A block
with a `charge` is placed like any block, and a detonator sets off its holder's. A blast's pressure
falls with distance as a real one's does: it cuts the ground (more when packed in by solid blocks),
throws rubble, hurts and pushes players, breaks machines, and sets off charges close beside it.

```ts check
const blued = art.of("steel", { base: ["#2f3238"] })
const slide = shape.box({ at: [0, 3], size: [3.2, 0.5, 0.45], material: blued })
content.items.create("arms:m1911", {
    shape: shape.box({ at: [0, 1.2], size: [0.7, 2, 0.4], material: blued }),
    grain: 128,
    moving: { slide: { shape: slide, by: [-0.6, 0] } },
    gun: { sound: "arms:m1911", round: "arms:45_acp", speed: 253, grams: 14.9, mm: 11.5, kg: 1.1, rate: 6, magazine: 7, reload: 1.7 },
})
content.blocks.create("arms:charge", { matter: "rubber", texture: putty, charge: { joules: 1.05e7 } })
content.items.create("arms:detonator", { shape: detonator, detonator: { range: 120 } })
```

When each moving part moves is the engine's, by the gun's `action`: a slide snaps back as it fires and stays back on an empty
magazine, a bolt's turned and drawn between shots, a magazine drops out and a new one goes in, a hand going with it. Moving,
firing from the hip and firing fast all spread its shots. A shot goes on through what's
thin and weak, slower: by the crushing strength of what the block's made of, and how much of the block it fills.

A spout pours its matter while the dig button's held. Each drop flies through the air like a shot and
is poured into the world's matter where it lands, so what it does there is what that matter does:
water spreads and puts out fires, lava sets wood alight and cools to rock. A drop that strikes a hotter
block takes heat from it (water boils off a fire); a hotter drop is a spark on what it strikes. R
fills the tank from that liquid within a couple of blocks, or anywhere in creative.

```ts check
content.items.create("arms:water_gun", {
    shape: waterGun,
    spout: { matter: "water", rate: 15, litres: 0.08, speed: 13, tank: 6, effect: "arms:water_jet" },
})
```

Bullets breaking what they hit comes later.

## biomes

What the ground, plants and surface are made of where the world generator puts each biome. Not
designed yet: it comes with the generator's controls.
