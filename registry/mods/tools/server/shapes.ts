// Each form of tool as a shape: a haft or grip, a head or blade, and what joins them, in the materials of the kit it's
// given. Built in sixteenths of a metre, so each is as long as the real thing; the icon is drawn from the shape.
import type { Kit } from "./looks"

// Every tool's built upright, its haft along x = 8.5 from the foot (y 0.5) up, the head at the top,
// then leant over as a whole. The world's axes: x right, y up, z toward you, in sixteenths of a metre.
const LEAN = -32
type Outline = readonly (readonly [number, number])[]

/** A haft from the foot up to `top`. */
const haft = (k: Kit, top: number) => shape.capsule({ from: [8.5, 0.5], to: [8.5, top], r: 0.85, r2: 0.75, material: k.haft })
/** A collar, or a lashing, round the haft at `y`. */
const joined = (k: Kit, y: number, size: ShapeVec = [2.3, 2.4, 2.3]) => shape.box({ at: [8.5, y], size: size, bevel: 0.4, material: k.join })
const plate = (points: Outline, depth: number, bevel: number, material: ArtMaterial) => shape.prism({ points: points, depth: depth, bevel: bevel, material: material })
/** What does the cutting, a little proud of the body it's set in: a gem's edge shows, a steel one's is the same steel. */
const edged = (points: Outline, depth: number, k: Kit) => plate(points, depth + 0.3, 0.2, k.edge)
const lean = (...parts: Shape[]) => shape.union(...parts).turn(LEAN)

// a knapped axe's head lashed on; a forged one bearded, off the haft's left, a short poll to its right
const axe = (k: Kit) => k.rough
    ? lean(
        haft(k, 14.8),
        plate([[9, 13.4], [9, 9.6], [6.4, 8.4], [3.4, 6.6], [2.4, 7.8], [2.1, 11.4], [2.6, 15.0], [3.6, 15.6], [6.2, 14.2]], 1.8, 0.6, k.body),
        joined(k, 11.5, [2.3, 3.4, 2.3]))
    : lean(
        haft(k, 15),
        plate([[9, 14.8], [9, 11.4], [7.4, 11.2], [5.6, 10.0], [4.0, 9.2], [3.2, 10.4], [3.0, 12.8], [3.4, 15.0], [4.5, 15.6], [6.6, 14.6], [7.6, 15.0]], 1.6, 0.5, k.body),
        edged([[4.8, 9.4], [4.0, 9.0], [3.1, 10.3], [2.8, 12.8], [3.2, 15.1], [4.3, 15.8], [4.7, 15.4], [4.2, 12.8]], 1.0, k),
        shape.box({ at: [10.2, 12.8], size: [1.8, 3.0, 1.9], bevel: 0.4, material: k.body }),
        joined(k, 12.8, [2.4, 4.0, 2.4]))

// a bar bent over the haft's top, both points drawn down, through a collar
const pickaxe = (k: Kit) => lean(
    haft(k, 13.8),
    shape.arc({ at: [8.5, 6.6], radius: 7, r: 1.25, from: 150, to: 30, taper: 0.7, depth: 0.85, material: k.body }),
    shape.capsule({ from: [3.5, 11.4], to: [2.2, 9.9], r: 0.75, r2: 0.4, material: k.edge }),
    shape.capsule({ from: [13.5, 11.4], to: [14.8, 9.9], r: 0.75, r2: 0.4, material: k.edge }),
    joined(k, 13.0, [2.4, 2.4, 2.4]))

// a spade's blade, rounded to a point, on a socket
const shovel = (k: Kit) => lean(
    haft(k, 10.2),
    plate([[6.0, 9.6], [11.0, 9.6], [11.2, 13.4], [10.2, 15.2], [8.5, 15.9], [6.8, 15.2], [5.8, 13.4]], 1.0, 0.4, k.body),
    edged([[5.8, 13.6], [6.8, 15.3], [8.5, 16.0], [10.2, 15.3], [11.2, 13.6], [9.9, 14.4], [8.5, 14.9], [7.1, 14.4]], 0.6, k),
    joined(k, 9.4, [2.0, 2.0, 2.0]))

// a flat blade set square across the haft's top, its edge down
const hoe = (k: Kit) => lean(
    haft(k, 14.6),
    plate([[8.5, 15.4], [8.5, 13.4], [4.2, 12.2], [2.6, 11.0], [2.4, 12.6], [4.0, 14.2]], 1.4, 0.35, k.body),
    edged([[4.3, 12.2], [2.5, 10.8], [2.2, 12.7], [3.4, 13.6]], 1.0, k),
    joined(k, 14.2, [2.2, 2.4, 2.2]))

// a hand saw: a wooden grip, the blade widening from its toe to its heel, teeth down its left edge
const TEETH: [number, number][] = []
for (let y = 15.4; y > 5.0; y -= 1.6) {
    const edge = 7.4 - (15.4 - y) * 0.17 // (the edge leans out toward the heel)
    TEETH.push([edge - 1.0, y - 0.8], [edge - 0.2, y - 1.6])
}
const saw = (k: Kit) => lean(
    plate([[7.2, 0.4], [11.2, 0.4], [11.6, 2.6], [10.9, 5.0], [6.4, 5.0], [6.6, 2.6]], 1.6, 0.6, k.haft),
    plate([[10.8, 4.4], [10.0, 15.6], [7.4, 15.6], ...TEETH, [5.0, 4.4]], 0.7, 0.2, k.body),
    ...(k.edge === k.body ? [] : [plate([[7.9, 15.6], [7.4, 15.6], ...TEETH, [5.0, 4.4], [6.4, 4.4]], 1.0, 0.1, k.edge)]))

// a square head through the haft, one face to strike with and a drawn-down peen behind
const hammer = (k: Kit) => lean(
    haft(k, 14.6),
    shape.box({ at: [7.2, 12.8], size: [6.0, 3.6, 3.2], bevel: 0.6, material: k.body }),
    shape.box({ at: [4.0, 12.8], size: [1.4, 4.2, 3.8], bevel: 0.5, material: k.edge }),
    plate([[10, 14.5], [10, 11.1], [13.2, 12.2], [13.2, 13.4]], 2.4, 0.5, k.body),
    joined(k, 10.7, [2.2, 1.0, 2.2]))

// a stout grip to strike, a narrow bar from it, spread at its end to a flat edge
const chisel = (k: Kit) => lean(
    shape.capsule({ from: [8.5, 2.0], to: [8.5, 6.2], r: 1.4, r2: 1.1, material: k.haft }),
    joined(k, 0.9, [3.0, 1.0, 3.0]),
    joined(k, 7.0, [2.2, 1.0, 2.2]),
    plate([[7.8, 7.2], [9.2, 7.2], [9.2, 11.6], [10.3, 13.2], [6.7, 13.2], [7.8, 11.6]], 1.4, 0.3, k.body),
    edged([[7.2, 12.4], [9.8, 12.4], [10.6, 14.2], [6.4, 14.2]], 0.8, k))

// a single edge, its back straight and its belly curved up to the point
const knife = (k: Kit) => lean(
    shape.capsule({ from: [8.5, 1.0], to: [8.5, 5.0], r: 1.05, r2: 0.95, material: k.haft }),
    joined(k, 5.6, [2.4, 0.9, 1.7]),
    plate([[9.5, 5.8], [9.5, 12.4], [8.9, 13.6], [7.6, 11.6], [7.1, 9.0], [7.3, 5.8]], 0.9, 0.3, k.body),
    edged([[8.0, 5.8], [7.8, 9.0], [8.3, 11.4], [9.0, 13.8], [7.5, 11.9], [6.9, 9.0], [7.1, 5.8]], 0.5, k))

/** A curved blade's outline: round `at`, from one angle to another (degrees), `wide` at its heel and thinning to its point. */
function crescent(at: readonly [number, number], radius: number, wide: number, from: number, to: number): Outline {
    const STEPS = 9, TIP = 0.9 // (thinner, and it comes apart at the world's grain)
    const on = (r: number, k: number): [number, number] => {
        const a = ((from + ((to - from) * k) / STEPS) * Math.PI) / 180
        return [at[0] + r * Math.cos(a), at[1] + r * Math.sin(a)]
    }
    const outer = Array.from({ length: STEPS + 1 }, (_, k) => on(radius, k))
    const inner = Array.from({ length: STEPS + 1 }, (_, k) => on(radius - Math.max(Math.min(wide, TIP), wide * (1 - k / STEPS)), k)).reverse()
    return [...outer, ...inner]
}

// a hooked blade on a short grip, its edge inside the curve
const sickle = (k: Kit) => lean(
    shape.capsule({ from: [8.5, 0.8], to: [8.5, 4.8], r: 1.1, r2: 0.95, material: k.haft }),
    joined(k, 5.3, [2.1, 1.0, 2.1]),
    plate(crescent([6.6, 10.4], 5.2, 1.9, -62, 165), 0.9, 0.25, k.body),
    edged(crescent([6.6, 10.4], 3.9, 0.8, -58, 150), 0.5, k))

// a long haft with a grip out from it, and a long blade swept off its top
const scythe = (k: Kit) => lean(
    shape.capsule({ from: [9.5, -5], to: [9.5, 16.4], r: 0.8, r2: 0.7, material: k.haft }),
    shape.capsule({ from: [9.5, 5.2], to: [12.2, 6.0], r: 0.65, material: k.haft }),
    plate(crescent([5.6, 6.6], 10.2, 2.4, 66, 158), 0.9, 0.25, k.body),
    edged(crescent([5.6, 6.6], 8.3, 0.8, 70, 150), 0.5, k),
    shape.box({ at: [9.5, 15.4], size: [2.1, 2.4, 2.1], bevel: 0.5, material: k.join }))

// one springy bar bent round, its ends two blades that pass each other
const shears = (k: Kit) => lean(
    shape.arc({ at: [8.5, 3.4], radius: 2.4, r: 0.6, from: 150, to: 390, material: k.body }),
    shape.capsule({ from: [6.4, 4.5], to: [7.4, 8.4], r: 0.6, material: k.body }),
    shape.capsule({ from: [10.6, 4.5], to: [9.6, 8.4], r: 0.6, material: k.body }),
    shape.prism({ points: [[6.5, 8.0], [8.6, 8.0], [9.0, 15.4], [6.9, 11.6]], depth: 0.6, bevel: 0.2, z: 0.4, material: k.body }),
    shape.prism({ points: [[10.5, 8.0], [8.4, 8.0], [8.0, 15.4], [10.1, 11.6]], depth: 0.6, bevel: 0.2, z: -0.4, material: k.body }))

/** A sword: a wrapped grip, a guard `guard` wide, and a blade from it up to its point at `tip`. */
const sword = (guard: number, tip: number) => (k: Kit) => lean(
    shape.sphere({ at: [8.5, 0.6], r: 0.8, material: k.join }),
    shape.capsule({ from: [8.5, 0.9], to: [8.5, 3.5], r: 0.75, material: art.of("leather") }),
    shape.box({ at: [8.5, 3.85], size: [guard, 0.9, 1.4], bevel: 0.35, material: k.join }),
    plate([[7.55, 4.2], [9.45, 4.2], [9.3, tip - 2.2], [8.5, tip], [7.7, tip - 2.2]], 0.9, 0.35, k.body))

export const SHAPES: Readonly<Record<ToolForm, (k: Kit) => Shape>> = {
    axe: axe, pickaxe: pickaxe, shovel: shovel, hoe: hoe, saw: saw, hammer: hammer, chisel: chisel, knife: knife,
    sickle: sickle, scythe: scythe, shears: shears, longsword: sword(5.2, 15.8), shortsword: sword(3.8, 11.6),
}
