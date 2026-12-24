---
title: scenes
description: "Maps described, not placed: buildings of storeys and rooms, walls, streets, regions, marks and things, declared once by name and built in any world. Checked before they're built."
---

# scenes

A scene is a map described, not placed. A mod declares it once by name, with a `layout` saying what's in it;
a world places it wherever it's wanted and builds it in one call. Everything a game needs from it (where
players start, the door that's bought, the windows the horde comes through) is found by name, so the rules
hold no coordinates. Every scene is checked before it's built, and [`terra view`](/docs/cli/view) draws and
checks each one without the game.

```ts check
content.scenes.create("hello:camp", {
    ground: { block: "core:dirt", depth: 3, margin: 6 },
    clear: { up: 24, margin: 4 },
    walk: { from: "start", sealed: false },
    layout(scene) {
        const hut = scene.building("hut", {
            at: [0, 0], size: [10, 8], storeys: [4, 3], walls: "core:stone_bricks", floor: "materials:timber",
            roof: { kind: "gable", block: "core:slate", overhang: 1 },
        })
        hut.south.door("hut door", { width: 2, tags: ["entrance"] })
        hut.south.window("hut window", { width: 2, at: 6, sill: 1 })
        hut.stairs("hut stairs", { at: [2, 2], toward: "north", width: 2 })
        hut.storey(1).partition("bedroom wall", { along: "z", at: 5 }).door("bedroom door", { width: 1 })
        hut.mark("start", { at: "middle" })
        scene.paint({ from: [-4, -6], to: [14, -2], block: "core:gravel" })
        scene.thing("camp lamp", "props:lamp_post", { at: [-2, -4] })
    },
})
```

```ts check
game.players.on("join", async player => {
    const camp = player.world.scenes.place("hello:camp", [0, 40, 0])
    await camp.build()
    player.place(camp.point("start"))
})
```

## Places

Places in a scene are blocks from its origin: **x east, z north, y up from the ground**, whose top is y 0. The
origin is the ground's south-west corner; `place(name, at)` puts it at `at` in the world. A building's `size`
is wall to wall: `[10, 8]` puts its west wall at x 0 and its east wall at x 10. Along a wall, places count from
its west or south end, and nothing is cut at an end.

## What a layout can say

| | |
|---|---|
| `scene.building(name, def)` | Walls round a footprint, one storey on another (`storeys: [5, 4]`), floors between, a `roof` (gable, hip, shed, flat: a shell a stair thick). At `[x, z]` or `beside: [other, side]`, sharing the wall between. Overlap is refused. |
| `building.storey(i)` | One floor: its four sides, `partition` (an inner wall), `stairs` (a flight to the next floor, the floor above cut away over it), `mark`, `thing`. The building's own are its ground storey's. |
| `wall.door` / `wall.window` | Openings, rows counted from that storey's floor, open or filled shut (`fill`), `tags` for the game. A window's `outside` is a place on the ground, `reach` out. |
| `wall.thing` / `wall.mark` | Something on its face (outside, or `inside`), or a named patch of it. |
| `scene.wall` | A wall standing alone, straight: a fence, a map's edge. Cut gates in it. |
| `scene.paint` | The ground's top made something else: a street, a square. |
| `scene.region` | A named patch of ground the check must reach: a street, a zone. |
| `scene.mark` | A named place on the ground. |
| `scene.thing` | A [thing](#things) on the ground, facing a side. |
| `scene.blocks` / `scene.block` | Blocks put after everything else, shaped by a [form](#shapes): rubble, a step, a breach (`"air"`). |
| `scene.lay` | A [`shape`](/docs/mods/api/shape) laid at quarters: an arch, a column. |
| `scene.prefab` / `wall.prefab` | A [prefab](#prefabs), turned to face a side. |
| `storey.dress` | Furniture ([things](#things)) along its walls, facing in, off doorways and stairs. |
| `scene.repeat` / `scene.scatter` / `scene.random` | [Many of something](#many-of-something), seeded. |
| `scene.decay` / `scene.overgrow` / `scene.pass` | [Passes](#passes) over the whole scene once it's laid. |
| `scene.view` | A named place to look from: what `terra view --render` draws. |

Everything is laid in one order whatever order it's described in: the sky cleared, the ground laid and painted,
walls, floors, stairs, openings and their dressing, prefabs, things, loose blocks, then the passes. So a doorway
in a shared wall stays a doorway, and a stair is cut through the floor above it.

## Styles

How a building's built is its style: its walls, a base course, corner stones, a band at each upper floor, a
cornice of upside-down stairs under the eaves, its roof, and how its windows and doors are dressed. Declare one
and every building in it matches; anything a building says itself is laid over its style. A window is dressed
with glass panes, shutters, boards or bars, framed, with a sill out from the wall; a doorway is framed, and a
door [thing](#things) (the style's) stood in it facing out. A building `facing` a side names its walls `front`,
`back`, `left` and `right` (its own left, looking out), so one layout fronts any street.

Depth is what makes a building read. A style can stand its upper storeys out over the ground one (`jetty`), give
them walls of their own (`upper`: plaster over a cobble ground floor), and put a timber `frame` over them: posts
every few blocks and a beam at each floor, a quarter proud of the wall, kept clear of the windows. Its roof is a
shell a stair thick, as a carpenter builds one: surface stairs climbing from each eave, the same upside down under
them in its `under` block, so the attic and the eaves show a clean underside. It `overhang`s the walls, its eaves
hanging at their top; a gable's outermost columns are its `verge` (a dark trim), and the walls under it are closed
up to its underside in the style's `gable` block. Kinds: `gable`, `hip`, `shed` (one slope, `toward` its high wall,
a porch's lean-to) and `flat`.

Every wall is split into equal **bays**, mirrored about its middle (about the style's `bay` wide, or `bays: { front: 3 }`
on the building): a frame's posts stand on the bay lines, and a door or window given a `bay` instead of `at` is
centred in it, so fronts come out symmetric and an upper storey's windows stand over the ones below, jetty or not. A
style with `logs` lays its walls as logs along each wall, crossing at the corners, their ends standing out by turns.
A building placed `beside` another and `joined` is a **wing** of it: no wall of its own against the other, and its
roof runs on into the other's, the higher laid in each column, so an L, a cross-gabled entrance or a porch's
lean-to meets the house in valleys.

```ts check
content.styles.create("hello:terrace", {
    walls: { mix: [["core:stone_bricks", 8], ["core:cobble", 1]], by: "noise", scale: 3 },
    base: { block: "core:cobble" },
    corners: "core:stone",
    cornice: "core:stone",
    roof: { block: "core:slate", under: "materials:timber", kind: "gable", overhang: 1 },
    window: { dress: "shutters", frame: "materials:timber", sill: "core:stone" },
})

content.scenes.create("hello:street", {
    ground: { block: "core:dirt", depth: 2, margin: 6 },
    clear: { up: 24, margin: 4 },
    layout(scene) {
        const shop = scene.building("shop", { at: [0, 0], size: [8, 6], storeys: [4, 3], style: "hello:terrace", facing: "north" })
        shop.front.door("shop door", { width: 1 })
        shop.storey(1).front.window("upstairs", { width: 2 })
    },
})
```

Anywhere a scene takes a block it takes a **mix** too: blocks by weight, picked per block from the scene's
`seed`, `"random"` or clumped by `"noise"` as weathering lies. A scene laid twice is laid the same.

## Shapes

The finest grain is a quarter of a block (0.25 m). A block laid in a scene can be shaped by a **form**: a stock
shape (`slab`, `plate`, `half`, `panel`, `stairs`, `pane`, `post`, `beam`) made facing north (stairs climb
north, a pane runs east-west), turned to face a side, `upside` down or mirrored. Stairs take a `corner`, panes
and posts the sides they `joins` to. `quarters` gives a shape of its own. `world.set` and `world.fill` take a
form too, and `scene.lay` lays any `shape` at quarters, each block taking its majority material.

```ts
scene.block([4, 1, 0], "core:stone", { shape: "stairs", facing: "east" })
scene.blocks({ from: [0, 3, 0], to: [6, 3, 0], block: "core:slate", form: { shape: "slab", upside: true } })
```

## Prefabs

A prefab is a piece built once in its own frame (x to its right, y up, z ahead) and placed any number of times:
a porch, a market stall, a chimney. Placed facing a side, or mirrored, everything in it turns with it, the
shapes of its blocks too. Furniture and doors aren't prefabs: they're [things](#things), which a prefab places.

```ts check
content.prefabs.create("hello:porch", {
    build(p, params) {
        const wide = Number(params.wide ?? 3)
        p.fill([0, 1, 0], [wide - 1, 1, 0], "core:stone", { shape: "stairs", facing: "south" })
        p.fill([0, 1, 1], [0, 3, 1], "materials:timber", { shape: "post" })
    },
})
```

## Many of something

`scene.repeat({ from, to, every }, fn)` steps along a line: lamp posts down a street. `scene.scatter({ from,
to, count, apart }, fn)` drops up to `count` places at random, kept `apart`, off every building. `scene.random(
name)` is a stream of numbers for a layout's own choices. All are seeded by the scene and a name of their own,
so changing one moves no other.

## Passes

A pass works over the scene once it's laid, as a modifier works over a mesh. `scene.decay(name, { amount,
rubble })` crumbles exposed tops, more the higher, and drops rubble at their feet; `scene.overgrow(name, {
amount, with })` creeps moss up walls from the ground. `scene.pass(name, v => …)` is any other: `v.select({
blocks, open, in, rows })` finds blocks by what they are and which faces are open, `v.set` changes them. Passes
see what's laid before them, not each other's work.

## Things

A thing is something made of blocks, declared once and placed whole in any scene: a lamp post, a wall buy, a
machine. Its cells are offsets from where it's put, as it faces: x to its right, y up, z ahead. A scene names
it by its declared name; nothing is imported.

```ts check
content.things.create("hello:lamp_post", { cells: [
    { at: [0, 1, 0], block: "core:stone_bricks" },
    { at: [0, 2, 0], block: "core:stone_bricks" },
    { at: [0, 3, 0], block: "materials:torch" },
] })
```

## The check

`build()` checks first and builds nothing that fails, throwing `SCENE_INVALID` with every problem and its
place. `check()` returns them without building. It asks:

- **standing**: does every block hold to the ground (nothing floats)?
- **things**: is anything placed into a block already there?
- **reached**: with every door open, can every storey and region be walked to from `walk.from`?
- **sealed** (`walk.sealed`): with every opening shut, is the ground's edge out of reach?
- **windows**: is each window's outside open ground, outside every building?

A layout that asks for what can't be (a door past a wall's end, stairs out of their storey, a thing nobody
declared, a name used twice) is refused as it's described, by name.

## Finding what's in it

```ts
interface PlacedScene {
    readonly name: SceneName
    readonly whole: Area                    // its ground and what's on it, to the tallest roof and four over
    point(name: string): Vec3               // a mark
    area(name: string): Area                // a region, a wall's mark, a flight of stairs
    opening(name: string): SceneOpening     // open(), shut(), cells, outside, tags
    placed(name: string): PlacedThing       // where a thing stands, its blocks, tags
    readonly openings: readonly SceneOpening[]
    readonly things: readonly PlacedThing[]
    check(): string[]
    build(): Promise<void>                  // again, to make it new: a match's arena
}
```

*Not yet:* things that move (a door that swings, boards that come off one by one) and act on their own; rooms
checked one by one (a storey is reached as a whole); walls that aren't straight; ground that isn't flat.
