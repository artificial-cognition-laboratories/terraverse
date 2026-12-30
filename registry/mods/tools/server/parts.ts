// What the tools' and weapons' shapes are made with.
import type { Kit } from "./looks"

// Every tool's built upright, its haft along x = 8.5 from the foot (y 0.5) up, the head at the top,
// then leant over as a whole. The world's axes: x right, y up, z toward you, in sixteenths of a metre.
const LEAN = -32
export type Outline = readonly (readonly [number, number])[]

/** A haft from the foot up to `top`. */
export const haft = (k: Kit, top: number) => shape.capsule({ from: [8.5, 0.5], to: [8.5, top], r: 0.85, r2: 0.75, material: k.haft })
/** A collar, or a lashing, round the haft at `y`. */
export const joined = (k: Kit, y: number, size: ShapeVec = [2.3, 2.4, 2.3]) => shape.box({ at: [8.5, y], size: size, bevel: 0.4, material: k.join })
export const plate = (points: Outline, depth: number, bevel: number, material: ArtMaterial) => shape.prism({ points: points, depth: depth, bevel: bevel, material: material })
/** What does the cutting, a little proud of the body it's set in: a gem's edge shows, a steel one's is the same steel. */
export const edged = (points: Outline, depth: number, k: Kit) => plate(points, depth + 0.3, 0.2, k.edge)
export const lean = (...parts: Shape[]) => shape.union(...parts).turn(LEAN)
