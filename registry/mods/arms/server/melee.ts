// Modern arms for the hand (sprint 208): each a form (what it does is the engine's, forms.json) in the metal, or the
// wood, it's really of. Drawn lying along x, its grip to the left, then stood up to be held as a tool is.
import { all, ball, block, cutout, GRAIN, type P, plate, rod, taper, tube } from "./draw"
import { beech, blackSteel, brass, bright, drab, leather, parkerized, polymer, red, steel, walnut } from "./looks"

const LEAN = 58 // degrees up from lying: a tool's lean

function hand(name: string, called: string, form: ToolForm, of: GearMaterialId, body: Shape) {
    const held = body.turn(LEAN, [0, 0, 0])
    return content.items.create(`arms:${name}`, {
        description: called, shape: held, icon: art.icon(held, { size: 64 }), grain: GRAIN, form: form, of: of,
    })
}

/** An outline's lower edge ground bright: the same line, a strip of it. */
const ground = (line: readonly P[], up: number, w: number) =>
    plate([...line, ...[...line].reverse().map(([x, y]): P => [x, y + up])], w, bright)

// 18 cm of clipped blade, a leather-washer grip, a steel pommel
const knife = all(
    block([-1.2, 0.6], [-1.5, 1.5], 2.6, blackSteel, 0.4),
    taper([0.6, 11.6], 0, 1.4, 1.35, leather),
    ...[2, 4, 6, 8, 10].map(x => block([x, x + 0.8], [-1.6, 1.6], 2.7, blackSteel)),
    block([12, 12.8], [-3.2, 2.6], 2.6, blackSteel),
    plate([[12.8, -1.5], [27, -1.5], [29.6, -0.4], [31, 1.1], [26.4, 1.0], [24.4, 1.6], [12.8, 1.6]], 0.8, parkerized),
    ground([[14, -1.7], [27, -1.7], [29.8, -0.5], [31.2, 1.1]], 0.8, 0.8),
    block([15, 23.5], [0.2, 0.9], 1.6, parkerized))

// a broad blade, deepest near its end, two scales riveted
const machete = all(
    plate([[-1.4, -3.2], [0.6, -2], [10, -1.8], [12, -2.6], [12.4, 1.8], [0, 1.9], [-1.6, 0.6]], 2.8, polymer, 0.5),
    ...[2.4, 6, 9.6].map(x => tube([x, x + 0.8], 0, 0.5, brass, 1.4)),
    plate([[12.4, -1.8], [34, -2.6], [50, -4], [57, -2.6], [59, 0.4], [57.6, 1.8], [12.4, 1.8]], 0.8, parkerized),
    ground([[14, -2.0], [34, -2.8], [50, -4.2], [57.2, -2.8], [59.2, 0.4]], 1, 0.8),
    cutout([[1.0, -0.9], [2.2, -0.9], [2.2, 0.3], [1.0, 0.3]], 4))

// turned ash: a knob, a taped handle, swelling to the barrel
const bat = all(
    ball([-0.6, 0], 2.3, beech),
    taper([0, 26], 0, 1.35, 1.5, polymer),
    taper([25, 52], 0, 1.5, 3.1, beech),
    taper([52, 80], 0, 3.1, 3.2, beech),
    block([58, 58.8], [-3.3, 3.3], 6.6, red),
    block([60, 60.8], [-3.3, 3.3], 6.6, red))

// a bar, its end bent over to a split claw, the other drawn to a chisel
const crowbar = all(
    rod([2, 0], [54, 0], 1.15, red),
    rod([-3, -0.8], [2.4, 0], 0.9, red),
    plate([[-6, -2.0], [-2, -1.6], [-2, 0.2]], 2.6, steel),
    rod([54, 0], [59, 1.6], 1.15, red), rod([59, 1.6], [61.4, 5.4], 1.1, red), rod([61.4, 5.4], [59.8, 9.4], 1.0, red),
    plate([[60.9, 8.2], [58.8, 8.4], [55.2, 11.6], [57.4, 11.4]], 2.8, steel)
        .cut(plate([[54, 10.6], [57.6, 9.6], [57.6, 12.4], [54, 12.4]], 0.8, steel)))

// a red head on a curved ash haft: a broad bit, a pick behind it
const fireAxe = all(
    rod([-1, -2.2], [6, -0.2], 1.7, walnut), rod([6, -0.2], [36, 0.6], 1.45, walnut), rod([36, 0.6], [74, 0], 1.5, walnut),
    block([64, 73], [-2.4, 2.4], 4.4, red, 0.6),
    plate([[64.6, -2], [72.4, -2], [74.6, -9.6], [76.4, -13.6], [61.6, -13.6], [63.4, -9.6]], 2.6, red, 0.4),
    ground([[61.4, -14.6], [76.6, -14.6]], 1.8, 1.6),
    plate([[66, 2], [71.4, 2], [70, 9], [66.4, 15], [67.4, 8]], 2.2, red, 0.3),
    plate([[67.0, 11.6], [68.6, 11.4], [66.3, 15.4]], 1.6, bright))

// the M9: a bayonet, its muzzle ring over the guard, its sawback
const bayonet = all(
    block([-1.6, 0.4], [-1.7, 1.7], 2.8, blackSteel, 0.3),
    taper([0.4, 11.6], 0, 1.5, 1.4, drab),
    ...[2, 3.6, 5.2, 6.8, 8.4, 10].map(x => block([x, x + 0.8], [-1.6, 1.6], 2.8, drab)),
    block([12, 12.8], [-2.4, 4.6], 2.4, blackSteel),
    tube([11.6, 13.2], 3.6, 1.4, blackSteel).cut(tube([11, 14], 3.6, 0.8, blackSteel)),
    plate([[12.8, -1.7], [26, -1.7], [29, -0.8], [31, 0.8], [26.6, 0.8], [25.4, 1.7], [12.8, 1.7]], 0.8, blackSteel),
    ...[15, 16.6, 18.2, 19.8, 21.4].map(x => block([x, x + 0.8], [1.6, 2.4], 0.8, blackSteel)),
    ground([[14, -1.9], [26, -1.9], [29.2, -0.9], [31.2, 0.8]], 0.8, 0.8))

hand("combat_knife", "Combat knife", "dagger", "steel", knife)
hand("bayonet", "M9 bayonet", "dagger", "steel", bayonet)
hand("machete", "Machete", "machete", "steel", machete)
hand("baseball_bat", "Baseball bat", "bat", "wood", bat)
hand("crowbar", "Crowbar", "crowbar", "steel", crowbar)
hand("fire_axe", "Fire axe", "axe", "steel", fireAxe)
