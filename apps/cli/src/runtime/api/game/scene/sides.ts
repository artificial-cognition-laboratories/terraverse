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

export const OPPOSITE: Readonly<Record<Side, Side>> = { north: "south", south: "north", east: "west", west: "east" }

/** A building's sides named from the way it faces: its front, its back, and its own left and right (looking out of its front, as a prefab's frame is). */
export type Relative = "front" | "back" | "left" | "right"
const RIGHT_OF: Readonly<Record<Side, Side>> = { north: "east", east: "south", south: "west", west: "north" }
export function relative(facing: Side): Readonly<Record<Relative, Side>> {
    return { front: facing, back: OPPOSITE[facing], right: RIGHT_OF[facing], left: OPPOSITE[RIGHT_OF[facing]] }
}
