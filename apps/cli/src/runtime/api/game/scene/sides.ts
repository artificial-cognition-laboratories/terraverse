// A building's four sides, as data every decision reads: the axis its wall runs along and the one it's fixed on
// (as indices of a footprint's [x, z]), which edge of the building it stands on, and the way out of it.
// North is +z, east +x.

export type Side = "north" | "south" | "east" | "west"
/** A place or a size on the ground, in blocks: [x, z]. */
export type Flat = readonly [x: number, z: number]

export const SIDES: Readonly<Record<Side, { along: 0 | 1; across: 0 | 1; high: boolean; out: Flat }>> = {
    north: { along: 0, across: 1, high: true, out: [0, 1] },
    south: { along: 0, across: 1, high: false, out: [0, -1] },
    east: { along: 1, across: 0, high: true, out: [1, 0] },
    west: { along: 1, across: 0, high: false, out: [-1, 0] },
}
