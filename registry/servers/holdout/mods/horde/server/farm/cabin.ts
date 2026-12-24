// The cabin: the bigger house, east of the yard, its back the farm's east edge. Logs laid along every wall, crossing
// at the corners, on a cobble footing, under shingles with a stone underside. An L: the main block runs north-south
// with a loft over it, and a one-storey wing runs west off its north end toward the yard, their roofs meeting in a
// valley; in the L's corner, a porch on posts under a lean-to. Its back and south end are the farm's edge, and the
// horde breaks in through their windows, so the cabin is where the fight starts as often as where it ends: a door to
// the porch, one from the wing to the yard, a door between them, a stair to the loft and windows from it.
import { M } from "./materials"

const BARRICADE = { width: 2, height: 2, fill: M.boards, tags: ["room:yard"], reach: 3 } as const

export function cabin(scene: SceneLayout) {
    const cabin = scene.building("cabin", { at: [46, 20], size: [12, 22], storeys: [4, 4], style: "horde:cabin", facing: "west" })
    const down = cabin.storey(0), up = cabin.storey(1)
    // the wing: west off the north end, flush with it, one storey
    const wing = scene.building("cabin wing", { beside: [cabin, "west"], along: 11, joined: true, size: [10, 11], storeys: [4], style: "horde:cabin", facing: "south" })
    // the porch: in the L's corner, a deck on two posts under a lean-to off the cabin
    scene.building("cabin porch", {
        beside: [cabin, "west"], along: 3, joined: true, size: [5, 7], height: 3, style: "horde:porch", facing: "west",
    })

    // the front (west, onto the porch): its door, a window each side; through to the wing
    down.front.door("cabin door", { width: 2, bay: 1 })
    down.front.window("cabin window front", { width: 2, bay: 0, sill: 1 })
    down.front.door("cabin wing door", { width: 2, bay: 4 })
    // the back and the south end: the farm's edge, boarded windows the horde comes in by
    for (const bay of [1, 4]) down.back.window(`barricade cabin ${bay}`, { ...BARRICADE, bay: bay })
    down.left.window("barricade cabin south", { ...BARRICADE, bay: 1 })
    down.right.window("cabin window north", { width: 2, bay: 1, sill: 1 })
    down.stairs("cabin stairs", { at: [9, 2], toward: "north" })

    // the loft: windows over the porch to the yard (the wing's roof under the rest), and down each end
    for (const bay of [0, 2]) up.front.window(`loft window front ${bay}`, { width: 2, bay: bay, sill: 1, reach: 6 })
    up.left.window("loft window south", { width: 2, bay: 1, sill: 1 })
    up.right.window("loft window north", { width: 2, bay: 1, sill: 1 })
    up.mark("station loft", { at: [5, 11] })

    // the wing: a door to the yard on its west end, windows south over the porch and north
    wing.right.door("wing door", { width: 2, bay: 1 })
    wing.front.window("wing window south", { width: 2, bay: 1, sill: 1 })
    wing.back.window("wing window north", { width: 2, bay: 1, sill: 1 })
    wing.back.mark("buy cabin", { bay: 0, width: 2, height: 2, sill: 1 })
}
