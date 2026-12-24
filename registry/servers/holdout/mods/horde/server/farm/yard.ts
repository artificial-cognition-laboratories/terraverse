// The yard's cover, and the pieces it's built from (prefabs, made once in their own frame: x right, y up, z ahead).
// Every piece is here for a job, said beside it: a lane split, a choke made, a loop anchored. Nothing's here to fill
// space; open ground is open on purpose, the danger of crossing between the buildings.
import { M } from "./materials"

export function prefabs() {
    // a tractor, its big wheels behind: 4 long, chest high, a loop for a zombie or two
    content.prefabs.create("horde:tractor", {
        build(p) {
            p.fill([0, 1, 0], [1, 1, 3], M.steel)
            p.fill([0, 2, 2], [1, 2, 3], M.steel, { shape: "slab" })
            // the cab: a roof on four posts
            for (const [x, z] of [[0, 0], [1, 0], [0, 1], [1, 1]] as const) p.block([x, 2, z], M.steel, { shape: "post" })
            p.fill([0, 3, 0], [1, 3, 1], M.steel, { shape: "plate", upside: true })
            for (const x of [-1, 2]) {
                p.fill([x, 1, 0], [x, 2, 1], M.rubber)
                p.block([x, 1, 3], M.rubber)
            }
        },
    })
    // a flatbed truck, broken down: a long wall of steel with a cab to look over
    content.prefabs.create("horde:truck", {
        build(p) {
            p.fill([0, 1, 0], [2, 1, 4], M.steel)
            p.fill([0, 2, 0], [2, 2, 0], M.steel, { shape: "slab" })
            p.fill([0, 1, 5], [2, 3, 6], M.steel)
            p.fill([0, 3, 6], [2, 3, 6], M.glass, { shape: "pane", facing: "north" })
            for (const x of [-1, 3]) for (const z of [1, 5]) p.block([x, 1, z], M.rubber)
        },
    })
    // a chimney: a brick stack two wide against a wall, `height` high, a cap over it
    content.prefabs.create("horde:chimney", {
        build(p, params) {
            const h = Number(params.height ?? 12)
            p.fill([0, 1, 0], [1, h, 0], M.brick)
            p.fill([0, h + 1, 0], [1, h + 1, 0], M.brick, { shape: "slab" })
        },
    })
    // the well: a stone ring, a roof on two posts
    content.prefabs.create("horde:well", {
        build(p) {
            p.fill([0, 1, 0], [2, 1, 2], M.stone)
            p.block([1, 1, 1], "air")
            for (const x of [0, 2]) p.fill([x, 2, 1], [x, 3, 1], M.log, { shape: "post" })
            p.fill([0, 4, 0], [2, 4, 2], M.slate, { shape: "slab" })
        },
    })
    // a woodpile under a lean-to: chest high, long
    content.prefabs.create("horde:woodpile", {
        build(p) {
            p.fill([0, 1, 0], [4, 2, 0], M.log)
            p.fill([0, 3, 0], [4, 3, 0], M.log, { shape: "slab" })
        },
    })
    // the water tower: four legs, a tank high over them; seen from anywhere, it says where you are
    content.prefabs.create("horde:water_tower", {
        build(p) {
            for (const [x, z] of [[0, 0], [3, 0], [0, 3], [3, 3]] as const) p.fill([x, 1, z], [x, 8, z], M.log, { shape: "post" })
            p.fill([0, 9, 0], [3, 12, 3], M.timber)
            p.fill([1, 10, 1], [2, 12, 2], "air")
            p.fill([-1, 13, -1], [4, 13, 4], M.slate, { shape: "slab" })
        },
    })
    // a hay wagon: a bed on four wheels, low enough to see over and climb
    content.prefabs.create("horde:wagon", {
        build(p) {
            for (const x of [0, 2]) for (const z of [0, 3]) p.block([x, 1, z], M.log, { shape: "post" })
            p.fill([0, 2, 0], [2, 2, 3], M.timber, { shape: "slab" })
            p.fill([0, 3, 1], [1, 3, 2], M.hay)
        },
    })
}

export function cover(scene: SceneLayout) {
    // the tractor in the yard's south: the long line from the south barricades to the porch broken, a loop
    scene.prefab("tractor", "horde:tractor", { at: [27, 24], facing: "east" })
    // hay in the yard's middle: an L, two high, so the long line from the house's door to the cabin's is cut, and a
    // loop round it in the open
    scene.blocks({ from: [30, 1, 30], to: [33, 2, 30], block: M.hay })
    scene.blocks({ from: [30, 1, 31], to: [30, 2, 33], block: M.hay })
    scene.block([33, 3, 30], M.hay, { shape: "slab" })
    // the well before the house's door: a small loop by it
    scene.prefab("well", "horde:well", { at: [26, 39], facing: "south" })
    // the trough by the porch: low cover to fall back to from the cabin's door
    scene.blocks({ from: [38, 1, 22], to: [38, 1, 25], block: M.stone })
    // a picket fence along the house's front, open at its door: chest-high cover, a choke at the gap
    for (const [from, to] of [[26, 30], [36, 40]] as const) scene.blocks({ from: [24, 1, from], to: [24, 1, to], block: M.timber, form: { shape: "post", joins: ["north", "south"] } })
    // the woodpile in the garden: the north-west barricade hidden from the house's side door
    scene.prefab("woodpile", "horde:woodpile", { at: [8, 47], facing: "north" })
    // the water tower behind the cabin: the landmark, its legs cover by the north-east barricades
    scene.prefab("water tower", "horde:water_tower", { at: [50, 47], facing: "north" })
    // the wagon by the porch: the south-east barricade hidden from the cabin's door
    scene.prefab("wagon", "horde:wagon", { at: [35, 23], facing: "west" })
    // hay stacked in the yard's north, between the house's side door and the wing's: a loop by the garden
    scene.blocks({ from: [28, 1, 47], to: [30, 2, 48], block: M.hay })
    scene.block([29, 3, 47], M.hay, { shape: "slab" })
}
