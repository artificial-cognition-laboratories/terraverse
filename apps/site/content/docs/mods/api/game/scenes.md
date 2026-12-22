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
| `scene.building(name, def)` | Walls round a footprint, one storey on another (`storeys: [5, 4]`), floors between, a `roof` (flat, gable, hip). At `[x, z]` or `beside: [other, side]`, sharing the wall between. Overlap is refused. |
| `building.storey(i)` | One floor: its four sides, `partition` (an inner wall), `stairs` (a flight to the next floor, the floor above cut away over it), `mark`, `thing`. The building's own are its ground storey's. |
| `wall.door` / `wall.window` | Openings, rows counted from that storey's floor, open or filled shut (`fill`), `tags` for the game. A window's `outside` is a place on the ground, `reach` out. |
| `wall.thing` / `wall.mark` | Something on its face (outside, or `inside`), or a named patch of it. |
| `scene.wall` | A wall standing alone, straight: a fence, a map's edge. Cut gates in it. |
| `scene.paint` | The ground's top made something else: a street, a square. |
| `scene.region` | A named patch of ground the check must reach: a street, a zone. |
| `scene.mark` | A named place on the ground. |
| `scene.thing` | A [thing](#things) on the ground, facing a side. |
| `scene.blocks` | Blocks put after everything else: rubble, a breach (`"air"`). |

Everything is laid in one order whatever order it's described in: the sky cleared, the ground laid and painted,
walls, floors, stairs, openings, things, loose blocks. So a doorway in a shared wall stays a doorway, and a
stair is cut through the floor above it.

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
