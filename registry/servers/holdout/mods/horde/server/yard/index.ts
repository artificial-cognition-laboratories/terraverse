// The yard (sprints 186, 190): two rooms side by side, a scene (content.scenes) built new at the start of every
// match, so it's whole again whatever the last match broke. The Yard, where you start, and the Store behind a
// steel door, with the shotgun on its wall. Each room has two windows boarded with timber: the zombies come in
// there. Every place the rules use is the scene's, by name.
//
//    ┌───────────┬─────[W]─────┐   north
//    │           │             │
//   [W]  yard   [D]   store   [W]      [W] a window, 2 wide and 2 tall, boarded
//    │           │      gun    │       [D] the door, 2 wide and 3 tall, steel
//    └────[W]────┴─────────────┘
const WALL = "core:stone_bricks"
const BOARD = "materials:timber"
const DOOR = "materials:steel"
// the room each window lets the horde into (arena.ts reads the tag)
const yardRoom = { tags: ["room:yard"] }
const storeRoom = { tags: ["room:store"] }

/** The yard, declared: the arena places it by name; `terra view` draws it. */
content.scenes.create("horde:yard", {
    // flat stone round it where the horde gathers, and air over it past the tallest crowns
    ground: { block: "core:stone", depth: 4, margin: 6 },
    clear: { up: 32, margin: 8 },
    // shut, no one gets out and nothing gets in but by its windows and the door
    walk: { from: "start", sealed: true },
    layout(scene) {
        const yard = scene.building("yard", { at: [0, 0], size: [12, 16], height: 4, walls: WALL })
        const store = scene.building("store", { beside: [yard, "east"], size: [12, 16], height: 4, walls: WALL })
        store.west.door("door", { width: 2, height: 3, fill: DOOR })
        const boarded = { width: 2, height: 2, fill: BOARD } as const
        yard.south.window("yard-south", { ...boarded, ...yardRoom })
        yard.west.window("yard-west", { ...boarded, ...yardRoom })
        store.north.window("store-north", { ...boarded, at: 6, ...storeRoom })
        store.east.window("store-east", { ...boarded, ...storeRoom })
        yard.mark("start", { at: "middle" })
        store.north.mark("gun", { at: 4, width: 2, height: 2 })
    },
})
