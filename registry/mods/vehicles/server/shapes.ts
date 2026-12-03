// What the vehicles' shapes share.

/** Both sides of it: the same at z and -z. */
export const sides = (of: (z: 1 | -1) => Shape) => shape.union(of(1), of(-1))

type P = [x: number, y: number, z: number]

/** Round bar through each point in turn. */
export const bar = (material: ArtMaterial, r: number, ...points: P[]) =>
    shape.union(...points.slice(1).map((to, i) => shape.capsule({ from: points[i]!, to: to, r: r, material: material })))
