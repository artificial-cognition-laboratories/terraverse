// What goes bang: grenades thrown with their fuses burning, charges set down and set off by a detonator (or by another going
// off beside them). Each its real charge, in joules, and its own casing in the air.
import { all, ball, block, bow, disc, GRAIN, ribs, rod, at, tube } from "./draw"
import { petrolBurst, smokeCloud } from "./effects"
import { blackSteel, bright, cord, drab, olive, paper, polymer, red, steel, straw } from "./looks"

const TNT = 4.184e6 // J/kg
const splinter = (grams: number, mm: number) => ({ speed: 1300, grams: grams, mm: mm }) as const

function grenade(name: string, called: string, body: Shape, def: GrenadeDef, turn = 0) {
    content.items.create(`arms:${name}`, { description: called, shape: body, icon: art.icon(body.turn(turn, [0, 0]), { size: 64 }), grain: GRAIN, hold: { carry: "pistol", grip: at(0, 0) }, grenade: def })
}
/** A lever down its side and a ring through its pin, on a fuse at `y`. */
const fused = (y: number, r: number) => all(tube([-0.8, 0.8], y, 1, steel), rod([0, y - 0.6], [0, y + 1.6], 0.9, steel), rod([0.6, y + 1.8], [r + 0.6, y - 0.4], 0.5, steel), rod([r + 0.6, y - 0.4], [r + 0.8, y - 5.4], 0.5, steel), bow([-2.4, y + 1.2], 1.4, 0.35, 0, 360, bright))

// three sticks tied, their fuses twisted together
grenade("dynamite", "Dynamite", all(
    ...([[0, 1.5], [1.4, -0.9], [-1.4, -0.9]] as const).map(([x, z]) => all(rod([x, -8, z], [x, 8, z], 1.45, red), rod([x, 7.6, z], [x, 9, z], 1, paper))),
    ...[3.6, -3.6].map(y => block([-3.2, 3.2], [y - 0.4, y + 0.4], 5.6, cord)), rod([0, 9], [1.2, 12], 0.4, cord), rod([1.2, 12], [3.4, 13.4], 0.4, cord),
), { joules: 0.57 * 5e6, fuse: 5, throw: 13, sound: "arms:blast" }, -20)

// a cast-iron pineapple
grenade("mk2", "Mk 2 grenade", all(
    ball([0, -1], 2.7, olive), ball([0, 1], 2.7, olive), ...[-2.8, -0.9, 1, 2.9].map(y => block([-3, 3], [y - 0.3, y + 0.3], 6, drab, 1)), ...[-1.2, 1.2].map(x => block([x - 0.3, x + 0.3], [-3.6, 3.6], 6, drab, 1)), fused(4.2, 2.6),
), { joules: 0.06 * TNT, fragments: 60, fragment: splinter(3.5, 9), fuse: 4.5, throw: 15, sound: "arms:blast" })

// more blast than splinters, and a handle to throw it by
grenade("stick_grenade", "Stick grenade", all(rod([0, -14], [0, 9], 1.2, straw), rod([0, 10], [0, 17], 3.1, olive), block([-3.2, 3.2], [9, 10], 6, steel, 0.8), block([1.6, 3.8], [10.4, 15], [-0.6, 0.6], steel), rod([0, -15.4], [0, -14], 1.5, steel)),
    { joules: 0.17 * TNT, fragments: 40, fragment: splinter(1, 6), fuse: 4.5, throw: 18, sound: "arms:blast" }, -35)

grenade("m67", "M67 grenade", all(ball([0, 0], 3.2, olive), block([-3.2, 3.2], [-0.4, 0.4], 6.4, drab, 1.4), fused(3.8, 3)),
    { joules: 0.18 * 1.35 * TNT, fragments: 400, fragment: splinter(0.3, 4), fuse: 4, throw: 16, sound: "arms:blast" })

const bottle = art.material({ matter: "glass", base: ["#23402a", "#33593b", "#4a7a52", "#6f9f74"], rough: 0.15 })
grenade("molotov", "Molotov cocktail", all(rod([0, -7], [0, 2], 3.3, bottle), rod([0, 2.6], [0, 5], 2, bottle), rod([0, 5], [0, 10], 1.2, bottle), rod([0, 9.4], [1.2, 12.4], 1.2, paper), rod([1.2, 12.4], [3.6, 11], 0.9, paper), block([-3.4, 3.4], [-5, 0], 6.8, paper, 2)),
    { fire: 2.6, fuse: 8, strikes: true, throw: 14, effect: petrolBurst.name, sound: "arms:petrol" }, -20)

grenade("smoke", "Smoke grenade", all(rod([0, -5], [0, 4], 3, drab), block([-3, 3], [1, 2.4], 6, paper, 1.4), block([-2.6, 2.6], [4, 5.4], 5, steel, 1), fused(5.8, 2.6)),
    { fuse: 2, throw: 16, effect: smokeCloud.name, sound: "arms:smoke_hiss" })

// a block's sixteenths: x across it, y up, the way it faces -z (away from whoever set it down)
const inBlock = (from: ShapeVec3, to: ShapeVec3, m: ArtMaterial, bevel = 0) => shape.box({ at: [(from[0] + to[0]) / 2, (from[1] + to[1]) / 2, (from[2] + to[2]) / 2], size: [to[0] - from[0], to[1] - from[1], to[2] - from[2]], bevel: bevel, material: m })
type ShapeVec3 = readonly [number, number, number]

// seven hundred steel balls the way it faces, sixty degrees across, and nothing much behind
content.blocks.create("arms:claymore", {
    description: "Claymore mine",
    matter: "rubber", // TEMP(2026-12-29): until matter has an explosive
    shape: all(
        inBlock([2, 3, 7], [6, 9, 9], olive), inBlock([6, 3, 6], [10, 9, 8], olive), inBlock([10, 3, 7], [14, 9, 9], olive), inBlock([3, 5, 6], [5, 7, 7], drab), inBlock([11, 5, 6], [13, 7, 7], drab), inBlock([7, 5, 5], [9, 7, 6], drab),
        ...[3, 12].flatMap(x => [inBlock([x, 0, 5], [x + 1, 3, 6], blackSteel), inBlock([x, 0, 9], [x + 1, 3, 10], blackSteel), inBlock([x, 2, 6], [x + 1, 3, 9], blackSteel)]), inBlock([7, 9, 7], [9, 10, 8], blackSteel), inBlock([4, 9, 7], [5, 11, 8], steel),
    ),
    charge: { joules: 0.68 * 1.34 * TNT, fragments: 700, fragment: { speed: 1200, grams: 0.7, mm: 3.2 }, cone: 30, sound: "arms:blast" },
})

const putty = art.material({ matter: "rubber", base: ["#a39d8e", "#b8b2a2", "#cbc6b6", "#dad6c8"], rough: 1, fleck: 0.3 })
content.blocks.create("arms:c4", {
    description: "C4 charge",
    matter: "rubber", // TEMP(2026-12-29): until matter has an explosive
    shape: all(
        ...[1, 6, 11].map(x => inBlock([x, 0, 5], [x + 4, 4, 12], putty)), inBlock([0, 1, 4], [16, 3, 13], olive), inBlock([5, 4, 6], [11, 6, 11], polymer), inBlock([6, 6, 7], [8, 7, 8], red), inBlock([9, 6, 7], [10, 9, 8], steel), inBlock([2, 4, 8], [5, 5, 9], red), inBlock([11, 4, 9], [14, 5, 10], cord),
    ),
    charge: { joules: 1.7 * 1.34 * TNT, sound: "arms:blast" },
})

// the hand detonator: a moulded body, its aerial and the button under the thumb
content.items.create("arms:detonator", {
    description: "Detonator",
    shape: all(block([-2.6, 2.6], [-8, 5], 3, polymer, 0.8), block([-1.8, 1.8], [1, 3.6], 3.8, steel, 0.3), disc([0, -1.4], 1.1, 4.4, red), rod([1.8, 5], [1.8, 15], 0.4, blackSteel), ribs([-2.6, 2.6], [-7, -4], 3.6, 4, blackSteel)),
    grain: GRAIN,
    hold: { carry: "pistol", grip: at(0, -3) },
    detonator: { range: 120 },
})
