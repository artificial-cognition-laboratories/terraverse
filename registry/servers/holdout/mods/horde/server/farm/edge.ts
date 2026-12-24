// The edge: a fieldstone wall, three high, too high to climb out; the cabin's back and south end are the edge in the
// south-east, the wall running to its corners. In it the horde's barricades, boarded: two a side, and the cabin's back
// windows (cabin.ts). Each is set where a building stands between it and the next, so one player can't hold them all
// from one spot.
import { M } from "./materials"

/** The farm inside its wall: west to east, south to north. */
export const EDGE = { x0: 0, x1: 58, z0: 20, z1: 51 }
const WALL = { mix: [[M.fieldstone, 6], [M.stone, 3], ["core:basalt", 1]], by: "noise", scale: 4 } as const
// the horde comes in by these (arena.ts reads the tag); `reach`: where a zombie gathers outside
const BARRICADE = { width: 2, height: 2, fill: M.boards, tags: ["room:yard"], reach: 3 } as const

export function edge(scene: SceneLayout) {
    const { x0, x1, z0, z1 } = EDGE
    // the south: to the cabin's south-west corner, its south end the rest
    const south = scene.wall("south wall", { from: [x0, z0], to: [46, z0], height: 3, block: WALL })
    const north = scene.wall("north wall", { from: [x0, z1], to: [x1, z1], height: 3, block: WALL, facing: "north" })
    const west = scene.wall("west wall", { from: [x0, z0], to: [x0, z1], height: 3, block: WALL })
    // the east: from the cabin's north-east corner
    const east = scene.wall("east wall north", { from: [x1, 42], to: [x1, z1], height: 3, block: WALL, facing: "east" })
    // south: one by the house's corner, one by the cabin's
    south.window("barricade south west", { ...BARRICADE, at: 12 })
    south.window("barricade south east", { ...BARRICADE, at: 40 })
    // north: one into the garden, behind the woodpile; one by the tower
    north.window("barricade north west", { ...BARRICADE, at: 12 })
    north.window("barricade north east", { ...BARRICADE, at: 40 })
    // west: behind the farmhouse, one each end of its back lane
    west.window("barricade west south", { ...BARRICADE, at: 4 })
    west.window("barricade west north", { ...BARRICADE, at: 24 })
    // east, behind the cabin
    east.window("barricade east north", { ...BARRICADE, at: 4 })
}
