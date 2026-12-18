// The yard (sprint 186): two rooms side by side, built of blocks by code at the start of every match, so it's
// whole again whatever the last match broke. The Yard, where you start, and the Store behind a steel door,
// with the shotgun on its wall. Each room has two windows boarded with timber: the zombies come in there.
//
//   z 16 ┌───────────┬─────[W]─────┐        x along, z across, y up; the floor at `at`'s height
//        │           │             │
//       [W]  Yard   [D]   Store   [W]       [W] a window, 2 wide and 2 tall, boarded
//        │           │      gun    │        [D] the door, 2 wide and 3 tall, steel
//   z 0  └────[W]────┴─────────────┘
//        x 0        x 12          x 24

export const SIZE = { x: 24, z: 16, wall: 4 } as const
const APRON = 6 // blocks of flat ground round it, where the horde gathers
const SKY = 32 // air cleared over it: the tallest trees, so none grows through a wall
const CROWNS = 8 // and beyond the apron, so no crown overhangs it
const WALL: BlockName = "core:stone_bricks"
const BOARD: BlockName = "materials:timber"
const DOOR: BlockName = "materials:steel"

export type Room = "yard" | "store"
export type Window = {
    room: Room
    /** Its boards, low first. */
    boards: readonly Vec3[]
    /** Where a zombie comes from, outside it. */
    outside: Vec3
}

export function Yard(opts: { world: World; at: Vec3 }) {
    const [ox, oy, oz] = opts.at
    const p = (x: number, y: number, z: number): Vec3 => [ox + x, oy + y, oz + z]
    const area = (a: Vec3, b: Vec3): Area => ({ min: a, max: b })
    const whole = area(p(-APRON, 0, -APRON), p(SIZE.x + APRON, SIZE.wall + 4, SIZE.z + APRON))
    const sky = area(p(-APRON - CROWNS, 1, -APRON - CROWNS), p(SIZE.x + APRON + CROWNS, SKY, SIZE.z + APRON + CROWNS))

    // a window in a wall: two boards wide, two tall, from (x, z) along the wall; `out` the way outside
    const window = (room: Room, x: number, z: number, along: "x" | "z", out: readonly [number, number]): Window => {
        const boards: Vec3[] = []
        for (const y of [1, 2]) for (const i of [0, 1]) boards.push(along === "x" ? p(x + i, y, z) : p(x, y, z + i))
        const [mx, mz] = along === "x" ? [x + 0.5, z] : [x, z + 0.5]
        return { room: room, boards: boards, outside: p(mx + out[0] * 4, 1, mz + out[1] * 4) }
    }
    const windows: readonly Window[] = [
        window("yard", 5, 0, "x", [0, -1]),
        window("yard", 0, 7, "z", [-1, 0]),
        window("store", 18, SIZE.z, "x", [0, 1]),
        window("store", SIZE.x, 7, "z", [1, 0]),
    ]
    const door = area(p(12, 1, 7), p(12, 3, 8))

    /** The land made, levelled and the yard built on it, as new. */
    async function build(): Promise<void> {
        await opts.world.load(sky)
        const w = opts.world
        // clear over it, trees and all, then solid under it, a floor of stone
        w.fill(sky, "air")
        w.fill(area(p(-APRON, -3, -APRON), p(SIZE.x + APRON, 0, SIZE.z + APRON)), "core:stone")
        // its four walls and the one between the rooms
        for (const [a, b] of [
            [p(0, 1, 0), p(SIZE.x, SIZE.wall, 0)], [p(0, 1, SIZE.z), p(SIZE.x, SIZE.wall, SIZE.z)],
            [p(0, 1, 0), p(0, SIZE.wall, SIZE.z)], [p(SIZE.x, 1, 0), p(SIZE.x, SIZE.wall, SIZE.z)],
            [p(12, 1, 0), p(12, SIZE.wall, SIZE.z)],
        ] as const) w.fill(area(a, b), WALL)
        for (const win of windows) for (const b of win.boards) w.set(b, BOARD)
        w.fill(door, DOOR)
    }

    return {
        world: opts.world,
        whole: whole,
        windows: windows,
        door: door,
        /** Where players stand at the start: the Yard's middle. */
        start: p(6, 1, 8),
        /** The shotgun's place on the Store's back wall, and the floor before it. */
        gun: area(p(16, 1, SIZE.z), p(17, 2, SIZE.z)),
        build: build,
        openDoor: () => opts.world.fill(door, "air"),
        /** A window's board back, the lowest missing first; false when it's whole. */
        board: (win: Window): boolean => {
            const gone = win.boards.find(b => opts.world.get(b) === "air")
            if (!gone) return false
            opts.world.set(gone, BOARD)
            return true
        },
        boarded: (win: Window): number => win.boards.filter(b => opts.world.get(b) === BOARD).length,
    }
}

export type YardT = ReturnType<typeof Yard>
