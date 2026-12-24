// The farmhouse: the strong point, west of the yard. Two storeys, fronting east; a cobble ground floor, and over it
// plaster in a dark frame standing a block out. Its front is three bays: a window either side and, in the middle, a
// gabled entrance standing out of it, the front door at its foot, its roof meeting the house's in two valleys. Two
// ways in (the front door, a side door north into the garden), one stair up, so it's tight to hold and quick to be
// trapped in. Its windows are open frames, to shoot from.
import { M } from "./materials"

export function house(scene: SceneLayout) {
    // its ridge runs north-south, so its front is a long eave for the entrance's gable to break
    const house = scene.building("farmhouse", {
        at: [6, 26], size: [12, 14], storeys: [4, 5], style: "horde:farmhouse", facing: "east",
        bays: { front: 3, left: 3 }, roof: { runs: "z" },
    })
    const down = house.storey(0), up = house.storey(1)
    // the entrance: the front's middle bay stood out four, up both storeys, its own gable (none jettied: it's the hall)
    const hall = scene.building("farmhouse hall", {
        beside: [house, "east"], along: 5, joined: true, size: [4, 4], storeys: [4, 5], style: "horde:farmhouse", facing: "east", jetty: 0,
    })
    hall.front.door("house front door", { width: 2, bay: 0 })
    down.front.door("house hall door", { width: 2, bay: 1 })
    hall.storey(1).front.window("house upstairs front", { width: 2, bay: 0, sill: 1 })
    up.front.door("house upstairs hall door", { width: 2, bay: 1 })

    // a window in each outer bay, upstairs and down
    for (const bay of [0, 2]) {
        down.front.window(`house window front ${bay}`, { width: 2, bay: bay, sill: 1 })
        up.front.window(`house upstairs front ${bay}`, { width: 2, bay: bay, sill: 1 })
        down.back.window(`house window back ${bay}`, { width: 2, bay: bay, sill: 1 })
        up.back.window(`house upstairs back ${bay}`, { width: 2, bay: bay, sill: 1 })
    }
    // the side door into the garden, and windows either side
    down.left.door("house side door", { width: 1, bay: 1 })
    down.right.window("house window south", { width: 2, bay: 1, sill: 1 })
    down.right.mark("gun", { bay: 0, width: 2, height: 2, sill: 1 })
    up.left.window("house upstairs north", { width: 2, bay: 1, sill: 1 })
    up.right.window("house upstairs south", { width: 2, bay: 1, sill: 1 })

    // the one stair: two wide, along the south wall, climbing east toward the hall
    down.stairs("house stairs", { at: [3, 1], toward: "east", width: 2 })
    up.mark("station upstairs", { at: [4, 9] })
    // a brick chimney up the back wall, between its windows, past the eaves
    house.back.prefab("chimney", "horde:chimney", { at: 6, params: { height: 15 } })
}
