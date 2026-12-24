// Evening: lamp posts along the yard, fires in drums where the horde comes from, a lantern by each door, a lamp in
// every room. Light marks the loops; the barricades' corners stay darker.
export function lights(scene: SceneLayout) {
    for (const [i, at] of ([[24, 24], [36, 24], [24, 42], [36, 44], [20, 23]] as const).entries())
        scene.thing(`lamp ${i + 1}`, "props:lamp_post", { at: at })
    for (const [i, at] of ([[33, 36], [12, 23], [52, 44], [37, 21]] as const).entries())
        scene.thing(`fire ${i + 1}`, "props:fire_barrel", { at: at })
    const find = (name: string) => scene.buildings.find(b => b.name === name)!
    const house = find("farmhouse"), hall = find("farmhouse hall"), cabin = find("cabin"), wing = find("cabin wing")
    // a lamp hung from each ceiling under a floor; under the roof's open underside, a lantern on a wall
    for (const b of [house, cabin]) {
        b.storey(0).thing(`${b.name} lamp`, "props:ceiling_lamp", { at: "middle", up: b.storey(0).height })
        b.storey(1).back.thing(`${b.name} upstairs lamp`, "props:lantern", { at: "middle", up: 2, inside: true })
    }
    wing.back.thing("cabin wing lamp", "props:lantern", { at: 8, up: 2, inside: true })
    // by the doors
    hall.left.thing("house lantern", "props:lantern", { at: 2 })
    cabin.front.thing("cabin lantern", "props:lantern", { at: 3 })
    wing.right.thing("wing lantern", "props:lantern", { at: 2 })
}
