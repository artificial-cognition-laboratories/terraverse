// Each form of weapon as a shape (sprint 208): a hilt or a haft, a blade or a head, in the materials of the kit it's
// given. Upright in sixteenths of a metre, as the tools are (shapes.ts), so each is as long as the real thing.
import type { Kit } from "./looks"
import { edged, haft, joined, lean, plate } from "./parts"

const LEATHER = art.of("leather")
const MID = 8.5 // the haft's line

/** A grip from `y0` to `y1`, wrapped, its pommel under it. */
const hilt = (k: Kit, y0: number, y1: number, pommel = 0.8) => [
    shape.sphere({ at: [MID, y0], r: pommel, material: k.join }),
    shape.capsule({ from: [MID, y0 + 0.3], to: [MID, y1], r: 0.72, material: LEATHER }),
]
const guard = (k: Kit, y: number, wide: number, tall = 0.9) => shape.box({ at: [MID, y], size: [wide, tall, 1.4], bevel: Math.min(0.35, tall * 0.4), material: k.join })
/** A straight double-edged blade, `wide` at its foot, drawn in to its point: its edges show, and a fuller down a broad one. */
function blade(k: Kit, foot: number, tip: number, wide: number, point: number) {
    const w = wide / 2, near = w * 0.82
    const outline = (by: number) => [[MID - w * by, foot], [MID + w * by, foot], [MID + near * by, tip - point], [MID, tip - (1 - by) * point], [MID - near * by, tip - point]] as const
    return [
        plate(outline(1), 0.55, 0.15, k.edge),
        plate(outline(0.62), 0.95, 0.3, k.body),
    ]
}
/** A long haft from `foot` up to `top`, standing below where a tool's would. */
const pole = (k: Kit, foot: number, top: number, r = 0.75) => shape.capsule({ from: [MID, foot], to: [MID, top], r: r, r2: r * 0.95, material: k.haft })

/** A knapped or carved point, or a forged one: leaf-shaped, on the end of a shaft. */
function point(k: Kit, foot: number, tip: number, wide: number) {
    const w = wide / 2, belly = foot + (tip - foot) * 0.32
    return [
        plate([[MID - w * 0.4, foot], [MID + w * 0.4, foot], [MID + w, belly], [MID, tip], [MID - w, belly]], 0.6, 0.2, k.edge),
        plate([[MID - w * 0.4, foot - 0.8], [MID + w * 0.4, foot - 0.8], [MID + w * 0.45, belly], [MID, tip - 1.4], [MID - w * 0.45, belly]], 1.1, 0.4, k.body),
    ]
}

/** A sword: `guard` wide, its blade `wide` and up to `tip`. */
const sword = (grip: number, across: number, wide: number, tip: number) => (k: Kit) => lean(
    ...hilt(k, 0.6, grip),
    guard(k, grip + 0.35, across),
    ...blade(k, grip + 0.7, tip, wide, 2.6))

// a rod of a blade behind a swept hilt: rings and a knuckle bow round the hand
const rapier = (k: Kit) => lean(
    ...hilt(k, 0.4, 3.2, 0.9),
    guard(k, 3.6, 5.6, 0.6),
    shape.arc({ at: [MID, 2.2], radius: 1.9, r: 0.35, from: 110, to: 250, material: k.join }),
    shape.sphere({ at: [MID, 4.0], r: 1.15, material: k.join }),
    ...blade(k, 4.2, 18.4, 1.15, 1.6))

// one edge, swept back to its point, a knuckle bow from guard to pommel
const sabre = (k: Kit) => lean(
    ...hilt(k, 0.6, 3.6),
    shape.arc({ at: [7.9, 2.2], radius: 1.9, r: 0.35, from: 95, to: 265, material: k.join }),
    guard(k, 4.0, 3.4, 0.7),
    plate([[7.6, 4.3], [9.4, 4.3], [9.5, 8.6], [10.2, 12.4], [11.8, 16.6], [9.7, 14.2], [8.1, 10.8], [7.6, 7.6]], 0.85, 0.3, k.body),
    edged([[7.5, 4.6], [8.3, 4.6], [8.4, 7.8], [8.9, 10.8], [10.3, 14.0], [12.0, 16.9], [9.4, 14.4], [7.8, 10.9], [7.3, 7.6]], 0.4, k))

// two hands on the grip, a ricasso with lugs over a broad guard
const greatsword = (k: Kit) => lean(
    ...hilt(k, -4.4, 1.6, 1.0),
    guard(k, 2.1, 8.4, 1.0),
    plate([[7.7, 2.5], [9.3, 2.5], [9.3, 4.8], [10.8, 5.4], [9.3, 5.9], [7.7, 5.9], [6.2, 5.4], [7.7, 4.8]], 1.0, 0.25, k.body),
    ...blade(k, 5.4, 20.4, 2.5, 3.0))

const dagger = (k: Kit) => k.rough
    ? lean(
        shape.capsule({ from: [MID, 1.4], to: [MID, 5.0], r: 0.85, material: k.haft }),
        joined(k, 5.4, [2.0, 1.4, 1.7]),
        ...blade(k, 5.6, 11.4, 1.9, 3.4))
    : lean(
        ...hilt(k, 1.4, 4.6, 0.75),
        guard(k, 4.9, 3.2, 0.7),
        ...blade(k, 5.2, 12.0, 1.6, 2.8))

/** A club: a bough thickening to its knotted end, or a bar studded. */
const club = (k: Kit) => k.rough
    ? lean(
        shape.capsule({ from: [MID, 0.6], to: [MID, 9.2], r: 0.85, r2: 1.15, material: k.haft }),
        shape.capsule({ from: [MID, 9.0], to: [MID, 14.2], r: 1.35, r2: 2.15, material: k.body }),
        ...([[-1.9, 11.8], [1.9, 13.2], [-1.6, 14.6], [1.5, 10.6]] as const).map(([x, y]) => shape.sphere({ at: [MID + x, y], r: 0.8, material: k.edge })),
        joined(k, 9.2, [2.8, 1.6, 2.8]))
    : lean(
        shape.capsule({ from: [MID, 0.6], to: [MID, 4.6], r: 0.95, material: LEATHER }),
        shape.capsule({ from: [MID, 4.6], to: [MID, 15.0], r: 0.95, r2: 1.8, material: k.body }),
        ...[8.4, 10.8, 13.2].flatMap(y => [-1, 1].map(side => shape.sphere({ at: [MID + side * (1.0 + (y - 5) * 0.09), y], r: 0.55, material: k.edge }))))

/** A flanged head on a haft: a stone one's a ball, lashed. */
const mace = (k: Kit) => k.rough
    ? lean(haft(k, 13.2), shape.sphere({ at: [MID, 13.4], r: 2.9, material: k.body }), joined(k, 10.6, [2.3, 2.0, 2.3]))
    : lean(
        haft(k, 11),
        shape.capsule({ from: [MID, 10.4], to: [MID, 15.6], r: 1.1, material: k.body }),
        ...[0, 60, 120].map(turn => plate([[5.6, 13.6], [6.8, 15.2], [10.2, 15.2], [11.4, 13.6], [10.4, 11.0], [6.6, 11.0]], 0.75, 0.2, k.edge).turn([0, turn, 0], [MID, 13, 0])),
        shape.capsule({ from: [MID, 15.4], to: [MID, 16.6], r: 0.7, r2: 0.35, material: k.edge }),
        joined(k, 10.0, [2.2, 1.0, 2.2]))

/** A square face to one side, a long beak to the other, a spike over it. */
const warhammer = (k: Kit) => k.rough
    ? lean(
        pole(k, -4, 14.6, 0.85),
        shape.capsule({ from: [4.4, 12.8], to: [12.4, 12.8], r: 2.1, r2: 1.3, material: k.body }),
        joined(k, 12.8, [2.4, 4.6, 4.6]))
    : lean(
        pole(k, -4, 14.4, 0.8),
        shape.box({ at: [7.0, 13.2], size: [4.6, 2.2, 2.2], bevel: 0.4, material: k.body }),
        shape.box({ at: [4.4, 13.2], size: [1.5, 3.2, 3.2], bevel: 0.4, material: k.edge }),
        plate([[9.4, 14.3], [9.4, 12.1], [12.2, 11.9], [14.6, 10.2], [13.2, 13.2], [11.8, 14.1]], 1.3, 0.4, k.edge),
        shape.capsule({ from: [MID, 14.2], to: [MID, 17.6], r: 0.75, r2: 0.35, material: k.edge }),
        joined(k, 13.2, [2.4, 3.2, 2.4]))

/** A broad bit to each side of a long haft. */
const battleaxe = (k: Kit) => {
    const bit = [[9, 14.6], [9, 11.0], [6.4, 10.4], [4.4, 8.4], [2.9, 10.0], [2.5, 12.8], [3.0, 15.6], [4.4, 17.0], [6.4, 15.2]] as const
    const edge = [[5.0, 8.9], [4.3, 8.0], [2.7, 9.9], [2.2, 12.8], [2.8, 15.8], [4.3, 17.4], [5.0, 16.6], [4.0, 14.9], [3.7, 12.8], [4.0, 10.7]] as const
    const over = (points: readonly (readonly [number, number])[]) => points.map(([x, y]) => [2 * MID - x, y] as const)
    return lean(
        pole(k, -3.4, 15.2, 0.85),
        plate(bit, 1.4, 0.45, k.body), edged(edge, 0.7, k),
        ...(k.rough ? [] : [plate(over(bit), 1.4, 0.45, k.body), edged(over(edge), 0.7, k)]),
        joined(k, 12.8, k.rough ? [2.4, 4.6, 2.4] : [2.4, 4.2, 2.4]))
}

const spear = (k: Kit) => lean(
    pole(k, -9.5, 13.6, 0.68),
    ...point(k, 13.4, 18.6, k.rough ? 2.4 : 2.0),
    joined(k, 13.0, [1.9, 2.2, 1.9]))

/** An axe's bit, a hook behind it and a long point over both. */
const halberd = (k: Kit) => lean(
    pole(k, -10.5, 13.4, 0.75),
    plate([[9, 13.4], [9, 9.4], [6.2, 9.8], [3.8, 8.0], [2.9, 10.2], [2.8, 12.8], [3.6, 14.8], [6.2, 12.8]], 1.2, 0.35, k.body),
    edged([[4.3, 8.5], [3.6, 7.6], [2.6, 10.1], [2.5, 12.9], [3.5, 15.3], [4.1, 14.4], [3.6, 12.8], [3.7, 10.3]], 0.6, k),
    plate([[8.6, 12.4], [8.6, 10.6], [11.4, 10.8], [13.4, 8.8], [12.6, 11.4], [11.0, 12.4]], 1.0, 0.3, k.edge),
    ...blade(k, 13.2, 19.4, 1.3, 2.2),
    joined(k, 11.4, [2.1, 4.8, 2.1]))

export const WEAPONS = {
    club: club, mace: mace, warhammer: warhammer, battleaxe: battleaxe, dagger: dagger,
    shortsword: sword(3.4, 3.8, 2.0, 12.4), longsword: sword(3.5, 5.6, 1.9, 17.4),
    sabre: sabre, rapier: rapier, greatsword: greatsword, spear: spear, halberd: halberd,
} as const satisfies Partial<Record<ToolForm, (k: Kit) => Shape>>
