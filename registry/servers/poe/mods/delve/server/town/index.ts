// The town (sprint 195): where every hunt starts and ends, at the middle of the disc. A square inside a low wall
// with a gate on each side, the forge on its north side (its wares, for coin) and the armourer's across from it
// (shut: there's no armour in the game yet). Declared as a scene (content.scenes), built the first time and kept.
//
//          ┌────────[gate]────────┐   north
//          │   ┌──forge──┐        │
//          │   │  anvil  │        │
//        [gate]   square    [gate]
//          │        ┌─armourer─┐  │
//          │        └──────────┘  │
//          └────────[gate]────────┘
const SIZE = 48
const MID = SIZE / 2
const GATE = { low: MID - 3, high: MID + 3 }

const M = {
    ground: "core:dirt",
    grass: "core:grass",
    square: "core:stone_bricks",
    road: "core:gravel",
    wall: "core:basalt",
    bricks: "core:stone_bricks",
    timber: "materials:timber",
    slate: "core:slate",
} as const satisfies Record<string, BlockName>

content.scenes.create("delve:town", {
    ground: { block: M.ground, depth: 3, extent: { from: [0, 0], to: [SIZE, SIZE] } },
    clear: { up: 24, margin: 4 },
    walk: { from: "start" },
    layout: town,
})

function town(scene: SceneLayout) {
    scene.paint({ from: [0, 0], to: [SIZE, SIZE], block: M.grass })
    scene.paint({ from: [10, 10], to: [SIZE - 10, SIZE - 10], block: M.square })
    scene.paint({ from: [GATE.low, 0], to: [GATE.high, SIZE], block: M.road })
    scene.paint({ from: [0, GATE.low], to: [SIZE, GATE.high], block: M.road })
    scene.mark("start", { at: [MID, MID] })

    // the wall, waist high, broken by a gate on each side
    const low = 2
    for (const [name, from, to, facing] of [
        ["south", [0, 0], [GATE.low, 0], "south"], ["south", [GATE.high, 0], [SIZE, 0], "south"],
        ["north", [0, SIZE], [GATE.low, SIZE], "north"], ["north", [GATE.high, SIZE], [SIZE, SIZE], "north"],
        ["west", [0, 0], [0, GATE.low], "west"], ["west", [0, GATE.high], [0, SIZE], "west"],
        ["east", [SIZE, 0], [SIZE, GATE.low], "east"], ["east", [SIZE, GATE.high], [SIZE, SIZE], "east"],
    ] as const)
        scene.wall(`${name} wall ${from[0]},${from[1]}`, { from: from, to: to, height: low, block: M.wall, facing: facing })

    // the forge: open to the square by its door, its anvil on the back wall
    const forge = scene.building("forge", {
        at: [13, 32], size: [14, 9], height: 4, walls: M.bricks, roof: { kind: "gable", block: M.slate, overhang: 1 },
    })
    forge.south.door("forge door", { width: 3 })
    forge.north.mark("anvil", { at: "middle", width: 3, height: 2, sill: 0 })
    forge.thing("hearth", "props:fire_barrel", { at: [2, 4] })

    // the apothecary's: a stall in the square's west side, its counter of brick, its still on a fire (sprint 196)
    scene.blocks({ from: [7, 0, MID - 7], to: [11, 0, MID - 7], block: M.bricks })
    scene.thing("apothecary still", "props:fire_barrel", { at: [9, MID - 9] })
    scene.thing("apothecary lamp", "props:lantern", { at: [11, MID - 7], up: 1 })
    scene.region("apothecary", { from: [7, MID - 6], to: [11, MID - 4] })

    // the armourer's
    const armourer = scene.building("armourer", {
        at: [22, 12], size: [12, 8], height: 4, walls: M.timber, roof: { kind: "gable", block: M.slate, overhang: 1 },
    })
    armourer.north.door("armourer door", { width: 2, fill: M.timber })
    armourer.north.mark("armourer sign", { at: "middle", width: 4, height: 3, sill: 0 })

    // lamps (it's always night here, rules.hour): the square's corners, a ring round the middle where heroes stand,
    // and a pair flanking each gate, so every way in and out is lit (a post lights about 13 out)
    const lamps: (readonly [number, number])[] = [
        [11, 11], [SIZE - 11, 11], [11, SIZE - 11], [SIZE - 11, SIZE - 11],
        [MID - 4, MID - 3], [MID + 4, MID - 3], [MID - 4, MID + 4], [MID + 4, MID + 4],
        [GATE.low - 2, 2], [GATE.high + 2, 2], [GATE.low - 2, SIZE - 2], [GATE.high + 2, SIZE - 2],
        [2, GATE.low - 2], [2, GATE.high + 2], [SIZE - 2, GATE.low - 2], [SIZE - 2, GATE.high + 2],
    ]
    for (const at of lamps) scene.thing(`lamp ${at[0]},${at[1]}`, "props:lamp_post", { at: at })
}

/** The town, placed with its middle at `at`. */
export function Town(opts: { world: World; at: Vec3 }) {
    const origin: Vec3 = [opts.at[0] - MID, opts.at[1], opts.at[2] - MID]
    const scene = opts.world.scenes.place("delve:town", origin)
    return {
        world: opts.world,
        /** Its middle, where heroes stand when they come. */
        middle: scene.point("start"),
        whole: scene.whole,
        anvil: scene.area("anvil"),
        armourer: scene.area("armourer sign"),
        apothecary: scene.area("apothecary"),
        build: () => scene.build(),
    }
}

export type TownT = ReturnType<typeof Town>
