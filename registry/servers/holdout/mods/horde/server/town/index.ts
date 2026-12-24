// The town (sprint 190): Holdout's next map, a derelict town round a square, about two acres (96 by 96) inside a
// ruined wall. Streets cross at the square; a building on each corner of them and more behind, every one walked
// into, some up stairs. The skeleton: shapes, storeys, rooms and materials. Doors are gaps for now (a door is an
// asset to come, placed in them), all but the bank vault's: steel, the one that's bought. The horde comes in by the
// ground floors' windows, boarded; the gun's sold from the vault's back wall. One room for the horde, for now: the
// whole town (the rules' zones are next).
// Declared (content.scenes) as horde:town; the arena places it by name. To see it: `terra view` in the server.

// x east, z north, from the town's south-west corner; streets 8 wide crossing at the square
const SIZE = 96
const STREET = { low: 44, high: 52 }
const SQUARE = { low: 36, high: 60 }

const M = {
    ground: "core:dirt",
    grass: "core:grass",
    street: "core:gravel",
    square: "core:stone_bricks",
    edge: "core:basalt",
    bricks: "core:stone_bricks",
    sandstone: "core:sandstone",
    limestone: "core:limestone",
    granite: "core:granite",
    timber: "materials:timber",
    log: "core:spruce_log",
    slate: "core:slate",
    steel: "materials:steel",
    rubble: "core:gravel",
    boards: "materials:timber",
} as const satisfies Record<string, BlockName>
// the horde comes in by these (arena.ts reads the tag): the ground floors' windows, boarded
const HORDE = { fill: M.boards, tags: ["room:yard"] }

content.scenes.create("horde:town", {
    ground: { block: M.ground, depth: 3, extent: { from: [0, 0], to: [SIZE, SIZE] } },
    clear: { up: 32, margin: 4 },
    walk: { from: "start", sealed: true },
    layout: town,
})

function town(scene: SceneLayout) {
    // the ground: grass, the two streets, the square where they cross
    scene.paint({ from: [0, 0], to: [SIZE, SIZE], block: M.grass })
    scene.paint({ from: [1, STREET.low], to: [SIZE - 1, STREET.high], block: M.street })
    scene.paint({ from: [STREET.low, 1], to: [STREET.high, SIZE - 1], block: M.street })
    scene.paint({ from: [SQUARE.low, SQUARE.low], to: [SQUARE.high, SQUARE.high], block: M.square })
    scene.region("square", { from: [SQUARE.low + 1, SQUARE.low + 1], to: [SQUARE.high - 1, SQUARE.high - 1] })
    scene.region("west street", { from: [2, STREET.low + 1], to: [SQUARE.low - 1, STREET.high - 1] })
    scene.region("east street", { from: [SQUARE.high + 1, STREET.low + 1], to: [SIZE - 2, STREET.high - 1] })
    scene.region("north street", { from: [STREET.low + 1, SQUARE.high + 1], to: [STREET.high - 1, SIZE - 2] })
    scene.region("south street", { from: [STREET.low + 1, 2], to: [STREET.high - 1, SQUARE.low - 1] })
    scene.mark("start", { at: [48, 48] })

    // the town's wall, all round: nothing gets out but over it
    scene.wall("south wall", { from: [0, 0], to: [SIZE, 0], height: 4, block: M.edge })
    scene.wall("north wall", { from: [0, SIZE], to: [SIZE, SIZE], height: 4, block: M.edge, facing: "north" })
    scene.wall("west wall", { from: [0, 0], to: [0, SIZE], height: 4, block: M.edge })
    scene.wall("east wall", { from: [SIZE, 0], to: [SIZE, SIZE], height: 4, block: M.edge, facing: "east" })

    northWest(scene)
    northEast(scene)
    southWest(scene)
    southEast(scene)
    lights(scene)
}

type Town = SceneLayout

/** The inn on the square's corner, two storeys of rooms; behind it the chapel and its tower. */
function northWest(scene: Town) {
    const inn = scene.building("inn", {
        at: [6, 56], size: [26, 16], storeys: [5, 4], walls: M.bricks, floor: M.timber,
        roof: { kind: "gable", block: M.slate, overhang: 1 },
    })
    inn.south.door("inn door", { width: 2, at: 12 })
    inn.east.door("inn side door", { width: 2, at: 7 })
    inn.south.window("inn window w", { ...HORDE, width: 3, at: 4, sill: 1 })
    inn.south.window("inn window e", { ...HORDE, width: 3, at: 18, sill: 1 })
    inn.partition("inn bar", { along: "z", at: 18 }).door("inn kitchen door", { width: 1, at: 3 })
    inn.stairs("inn stairs", { at: [2, 4], toward: "north", width: 2 })
    const up = inn.storey(1)
    up.partition("inn rooms w", { along: "z", at: 9 }).door("inn room 1 door", { width: 1, at: 13 })
    up.partition("inn rooms e", { along: "z", at: 17 }).door("inn room 2 door", { width: 1, at: 8 })
    for (const [i, at] of [3, 11, 20].entries()) up.south.window(`inn upstairs window ${i + 1}`, { width: 2, at: at, sill: 1 })

    const chapel = scene.building("chapel", { at: [8, 78], size: [14, 14], height: 8, walls: M.limestone, roof: { kind: "gable", block: M.slate, overhang: 1 } })
    chapel.south.door("chapel door", { width: 2 })
    chapel.west.window("chapel window w", { width: 1, height: 4, sill: 2, at: 4 })
    chapel.west.window("chapel window w2", { width: 1, height: 4, sill: 2, at: 9 })
    const tower = scene.building("tower", { beside: [chapel, "east"], size: [6, 6], height: 14, walls: M.limestone, roof: { kind: "hip", block: M.slate } })
    chapel.east.door("tower door", { width: 2, at: 2 })
    tower.east.window("tower window", { width: 2, height: 3, sill: 9, reach: 4 })
}

/** The store and the sheriff's office with its cells facing the street; a house and a barn behind. */
function northEast(scene: Town) {
    const store = scene.building("store", { at: [62, 56], size: [16, 14], height: 5, walls: M.sandstone, roof: { kind: "flat", block: M.timber, overhang: 1 } })
    store.south.door("store door", { width: 2, at: 4 })
    store.south.window("store window", { ...HORDE, width: 5, at: 8, sill: 1, height: 2 })
    store.west.door("store side door", { width: 2, at: 6 })

    const sheriff = scene.building("sheriff", { at: [80, 56], size: [13, 16], height: 5, walls: M.bricks, roof: { kind: "flat", block: M.slate } })
    sheriff.south.door("sheriff door", { width: 2, at: 3 })
    sheriff.west.window("sheriff window", { ...HORDE, width: 2, at: 6, sill: 1, reach: 1 })
    sheriff.partition("cells", { along: "z", at: 8, block: M.steel }).door("cell door", { width: 1, at: 7 })

    const house = scene.building("house", {
        at: [60, 76], size: [16, 14], storeys: [4, 4], walls: M.timber, floor: M.timber,
        roof: { kind: "hip", block: M.slate, overhang: 1 },
    })
    house.south.door("house door", { width: 2, at: 10 })
    house.south.window("house window", { ...HORDE, width: 2, at: 4, sill: 1 })
    house.stairs("house stairs", { at: [2, 3], toward: "north", width: 2 })
    house.storey(1).south.window("house upstairs window", { width: 2, at: 10, sill: 1 })
    house.storey(1).partition("house bedroom", { along: "z", at: 9 }).door("bedroom door", { width: 1, at: 6 })

    const barn = scene.building("barn", { at: [80, 78], size: [12, 14], height: 7, walls: M.timber, roof: { kind: "gable", block: M.log, overhang: 1 } })
    barn.west.door("barn door", { width: 4, height: 5, at: 5 })
}

/** The garage, a fenced yard behind it; the bank on the street, its vault at the back. */
function southWest(scene: Town) {
    const garage = scene.building("garage", { at: [4, 22], size: [18, 18], height: 6, walls: M.granite, roof: { kind: "flat", block: M.steel } })
    garage.north.door("garage door", { width: 6, height: 4 })
    garage.south.door("garage back door", { width: 2, at: 3 })
    garage.west.window("garage window", { ...HORDE, width: 3, at: 7, sill: 1, reach: 2 })
    scene.wall("yard fence w", { from: [4, 8], to: [4, 22], height: 2, block: M.log })
    scene.wall("yard fence e", { from: [22, 8], to: [22, 22], height: 2, block: M.log, facing: "east" })
    scene.wall("yard fence s", { from: [4, 8], to: [22, 8], height: 2, block: M.log })
    scene.region("garage yard", { from: [5, 9], to: [21, 21] })

    const bank = scene.building("bank", { at: [24, 22], size: [11, 16], height: 6, walls: M.limestone, roof: { kind: "flat", block: M.slate, overhang: 1 } })
    bank.north.door("bank door", { width: 2 })
    bank.east.window("bank window", { ...HORDE, width: 2, at: 10, sill: 1, reach: 1 })
    bank.partition("vault wall", { along: "x", at: 6, block: M.steel }).door("vault door", { width: 2, at: 5, fill: M.steel })
    bank.south.mark("gun", { at: 4, width: 2, height: 2, sill: 1 })
}

/** The town hall on the street, two storeys; a row of three shops behind it, the last burnt out. */
function southEast(scene: Town) {
    const hall = scene.building("hall", {
        at: [62, 22], size: [28, 14], storeys: [5, 5], walls: M.bricks, floor: M.timber,
        roof: { kind: "gable", block: M.slate, overhang: 1 },
    })
    hall.north.door("hall door", { width: 3 })
    hall.west.door("hall side door", { width: 2, at: 4 })
    for (const at of [4, 21]) hall.north.window(`hall window ${at}`, { ...HORDE, width: 3, at: at, sill: 1 })
    hall.stairs("hall stairs", { at: [2, 3], toward: "north", width: 2 })
    for (const at of [6, 13, 20]) hall.storey(1).north.window(`hall upstairs window ${at}`, { width: 3, at: at, sill: 1 })
    hall.storey(1).partition("hall office", { along: "z", at: 18 }).door("office door", { width: 1, at: 7 })

    const first = scene.building("bakery", { at: [60, 4], size: [10, 12], walls: M.sandstone, roof: { kind: "flat", block: M.timber } })
    const second = scene.building("tailor", { beside: [first, "east"], size: [10, 12], walls: M.bricks, roof: { kind: "flat", block: M.timber } })
    const third = scene.building("burnt shop", { beside: [second, "east"], size: [10, 12], walls: M.sandstone, roof: { kind: "flat", block: M.timber } })
    first.north.door("bakery door", { width: 2 })
    second.north.door("tailor door", { width: 2 })
    third.north.door("burnt shop door", { width: 2 })
    first.north.window("bakery window", { ...HORDE, width: 2, at: 2, sill: 1 })
    second.north.window("tailor window", { ...HORDE, width: 2, at: 2, sill: 1 })
    // the fire: its roof half gone, a breach in its front, rubble in the street
    scene.blocks({ from: [85, 5, 5], to: [89, 5, 15], block: "air" })
    scene.blocks({ from: [86, 1, 16], to: [88, 3, 16], block: "air" })
    scene.blocks({ from: [85, 1, 17], to: [89, 1, 18], block: M.rubble })
}

// Night (sprint 190 step 6): lamp posts down both sides of both streets and at the square's corners, fires in drums
// in the square and the streets, a lantern either side of every front door, a lamp in every room. The burnt shop,
// its roof gone, stays dark.

/** Each storey's rooms, by building, as places to hang a lamp ([x, z] from its corner); a storey not here, its middle. */
const ROOMS: Readonly<Record<string, readonly (readonly Flat[])[]>> = {
    inn: [[[9, 8], [22, 8]], [[4, 8], [13, 8], [21, 8]]],
    sheriff: [[[4, 8], [10, 8]]],
    bank: [[[5, 3], [5, 11]]],
    hall: [[[14, 8]], [[9, 8], [23, 8]]],
    house: [[[8, 7]], [[4, 7], [12, 7]]],
}
const DARK = new Set(["burnt shop"])
/** Each building's front door: the wall it's in, where it starts along it and how wide; a lantern either side. */
const PORCHES: readonly [string, "north" | "south" | "east" | "west", number, number][] = [
    ["inn", "south", 12, 2], ["chapel", "south", 6, 2], ["store", "south", 4, 2], ["sheriff", "south", 3, 2],
    ["house", "south", 10, 2], ["barn", "west", 5, 4], ["garage", "north", 6, 6], ["bank", "north", 4, 2],
    ["hall", "north", 12, 3], ["bakery", "north", 4, 2], ["tailor", "north", 4, 2],
]

function lights(scene: Town) {
    const along = [6, 18, 30, 66, 78, 90]
    for (const [i, a] of along.entries()) {
        scene.thing(`lamp w-e ${i} south`, "props:lamp_post", { at: [a, STREET.low - 1] })
        scene.thing(`lamp w-e ${i} north`, "props:lamp_post", { at: [a, STREET.high + 1] })
        scene.thing(`lamp s-n ${i} west`, "props:lamp_post", { at: [STREET.low - 1, a] })
        scene.thing(`lamp s-n ${i} east`, "props:lamp_post", { at: [STREET.high + 1, a] })
    }
    for (const [i, at] of ([[37, 37], [59, 37], [37, 59], [59, 59]] as const).entries())
        scene.thing(`lamp square ${i}`, "props:lamp_post", { at: at })
    for (const [i, at] of ([[42, 40], [54, 56], [20, 46], [76, 50], [50, 20], [46, 78]] as const).entries())
        scene.thing(`fire ${i}`, "props:fire_barrel", { at: at })

    const byName = new Map(scene.buildings.map(b => [b.name, b]))
    const building = (name: string): SceneBuilding => {
        const b = byName.get(name)
        if (!b) throw new Error(`the town has no building ${name}`)
        return b
    }
    for (const [name, side, at, width] of PORCHES) {
        const wall: SceneWall = building(name)[side]
        wall.thing(`${name} lantern left`, "props:lantern", { at: at - 1 })
        wall.thing(`${name} lantern right`, "props:lantern", { at: at + width })
    }
    for (const b of scene.buildings) {
        if (DARK.has(b.name)) continue
        for (const storey of b.storeys) {
            // under a pitched roof the top storey's open to its rafters: a lantern on its back wall
            if (storey === b.storeys.at(-1) && b.top > b.height + 1) {
                storey.back.thing(`${b.name} lamp ${storey.index}`, "props:lantern", { at: "middle", up: 2, inside: true })
                continue
            }
            const rooms = ROOMS[b.name]?.[storey.index] ?? ["middle" as const]
            for (const [i, at] of rooms.entries())
                storey.thing(`${b.name} lamp ${storey.index}.${i}`, "props:ceiling_lamp", { at: at, up: storey.height })
        }
    }
}
