// The cottage (sprint 197): one house built to the standard of a good hand-built one, rewritten whole each time it's
// looked at, to find what the scene API and the engine lack. Not a map: `terra view --match cottage --render`.
// First: a bench of logs laid every way, to see grain and shape together.
content.scenes.create("horde:cottage", {
    ground: { block: "core:dirt", depth: 2, extent: { from: [-12, -12], to: [24, 24] } },
    clear: { up: 20, margin: 2 },
    seed: "cottage",
    layout(scene) {
        scene.paint({ from: [-12, -12], to: [24, 24], block: "core:grass" })
        const LOG = "materials:stripped_log"
        // a beam along x, one along z, a post standing; the same in the forest's log
        scene.blocks({ from: [0, 1, 0], to: [5, 1, 0], block: LOG, form: { axis: "x" } })
        scene.blocks({ from: [0, 1, 2], to: [0, 1, 7], block: LOG, form: { axis: "z" } })
        scene.blocks({ from: [2, 1, 3], to: [2, 4, 3], block: LOG })
        scene.blocks({ from: [0, 2, 0], to: [5, 2, 0], block: "core:log", form: { axis: "x" } })
        scene.blocks({ from: [4, 1, 2], to: [4, 1, 7], block: "core:log", form: { axis: "z" } })
        // shaped: a beam along x cut to a half, and log stairs along z
        scene.blocks({ from: [7, 1, 0], to: [10, 1, 0], block: LOG, form: { shape: "beam", axis: "x" } })
        scene.blocks({ from: [7, 1, 2], to: [7, 1, 5], block: LOG, form: { shape: "stairs", facing: "east", axis: "z" } })
        // roofs: a gable, slate over spruce, a dark verge, plank gables; a hip; a shed
        const ROOF = { block: "materials:slate_bricks", under: "materials:spruce_planks", verge: "materials:dark_planks", overhang: 1 }
        scene.building("gable", { at: [-8, 8], size: [8, 6], height: 4, walls: "materials:plaster", gable: "materials:oak_planks", roof: { ...ROOF, kind: "gable" } })
        scene.building("hip", { at: [4, 10], size: [6, 6], height: 3, walls: "materials:cobble", roof: { ...ROOF, kind: "hip" } })
        scene.building("shed", { at: [13, 10], size: [4, 5], height: 3, walls: "materials:oak_planks", roof: { ...ROOF, kind: "shed", toward: "north" } })
        scene.view("bench", { from: [12, 5, -6], toward: [3, 1, 3] })
        scene.view("roofs", { from: [16, 9, -4], toward: [2, 5, 12] })
        scene.view("under the eaves", { from: [-10, 2, 4], toward: [-4, 6, 11] })
    },
})
