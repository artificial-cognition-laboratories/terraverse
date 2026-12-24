// The farm (sprint 197): Holdout's map, one zone, a farmstead at evening. Two houses face each other across a yard:
// the farmhouse (west), the strong point, few ways in and one stair; and the log cabin (east), bigger, an L round a
// porch, its back the farm's east edge, so the horde breaks in through it. A fieldstone wall closes the other three
// sides, the horde's barricades in it, spread so no one place sees them all.
//
//   z 56 ┌───────B───────────────────B──────┐   B: a barricade (the horde's way in)
//        │ garden  woodpile     hay   tower  B
//        B  ┌─────────┐               ┌──────┤
//        │  │farmhouse├┐ well   ┌─────┤      │
//        │  │ (2 fl.) ├┘  hay   │ wing│cabin B
//        │  └─────────┘  start  └porch┤(loft)│
//        B                tractor     │      B
//   z 16 └───────B───────────────────B─┴──────┘
//       x 0                                 x 58
//
// Loops: round the farmhouse (a lane each side, its back 6 wide), round the hay and the well in the yard, through the
// cabin (its door on the porch, its south door, the wing's door). Upstairs in the house is the one dead end.
// Places named for what's to come: the wall buys ("gun", "buy …") and the stations ("station …"), each across the
// map from the others, so nothing's bought twice from where you'd stand. Declared as horde:farm; `terra view`.
import { cabin } from "./cabin"
import { edge, EDGE } from "./edge"
import { house } from "./house"
import { lights } from "./lights"
import { M } from "./materials"
import { cover, prefabs } from "./yard"

// the farmhouse: a cobble ground floor, and over it plaster in a dark frame standing out a block, a slate roof over
// a timber underside, its verges dark
content.styles.create("horde:farmhouse", {
    walls: { mix: [[M.cobble, 8], [M.mossy, 2]], by: "noise", scale: 3 },
    upper: M.plaster,
    frame: { block: M.dark, every: 4, from: 1 },
    jetty: 1,
    corners: M.dark,
    floor: M.timber,
    gable: M.plaster,
    roof: { block: M.tiles, under: M.oldTimber, verge: M.dark, kind: "gable", overhang: 1 },
    window: { dress: "empty", lintel: M.dark, sill: M.oldTimber },
    door: { frame: M.dark, lintel: M.dark },
})
// the cabin: logs laid along its walls on a cobble footing, crossing at the corners; plank gables; shingles over a
// stone underside
content.styles.create("horde:cabin", {
    walls: M.log,
    logs: { ends: 1 },
    base: { block: M.cobble },
    floor: M.timber,
    gable: M.oldTimber,
    roof: { block: M.shingles, under: M.limestone, verge: M.dark, kind: "gable", overhang: 1 },
    window: { dress: "empty", lintel: M.beam, sill: M.dark },
    door: { frame: M.beam, lintel: M.beam },
})
// a porch: no walls, a log post at each open corner, a plank deck, a lean-to climbing to the house it stands against
// from its low edge on the posts, three clear of the deck
content.styles.create("horde:porch", {
    walls: "air",
    corners: M.beam,
    floor: M.timber,
    roof: { block: M.shingles, under: M.oldTimber, kind: "shed", toward: "east", overhang: 0 },
})
prefabs()

content.scenes.create("horde:farm", {
    ground: { block: M.ground, depth: 3, extent: { from: [EDGE.x0 - 8, EDGE.z0 - 8], to: [EDGE.x1 + 8, EDGE.z1 + 8] } },
    // (wide: whatever stood here before, an older map built in the same world, is cleared with it)
    clear: { up: 24, margin: 48 },
    walk: { from: "start", sealed: true },
    seed: "holdout farm",
    layout(scene) {
        // the ground: rough grass, worn to dirt along the track from the south gate to the cabin's porch
        scene.paint({ from: [EDGE.x0 - 8, EDGE.z0 - 8], to: [EDGE.x1 + 8, EDGE.z1 + 8], block: { mix: [[M.grass, 8], [M.dryGrass, 2], [M.ground, 1]], by: "noise", scale: 5 } })
        scene.paint({ from: [24, 21], to: [27, 26], block: { mix: [[M.ground, 4], [M.gravel, 1]] } })
        scene.paint({ from: [24, 26], to: [40, 29], block: { mix: [[M.ground, 4], [M.gravel, 1]] } })

        edge(scene)
        house(scene)
        cabin(scene)
        cover(scene)
        lights(scene)

        // where the check must reach, and where the rules start everyone
        scene.region("yard", { from: [26, 27], to: [34, 44] })
        scene.region("garden", { from: [3, 44], to: [20, 49] })
        scene.region("house back", { from: [2, 28], to: [3, 40] })
        scene.region("behind the cabin", { from: [47, 44], to: [56, 46] })
        scene.mark("start", { at: [30, 26] })
        scene.mark("station tower", { at: [54, 50] })
        scene.mark("station gate", { at: [6, 23] })

        // where it's looked at from (terra view --render)
        scene.view("over the farm", { from: [-6, 30, 8], toward: [30, 0, 36] })
        scene.view("house", { from: [36, 9, 22], toward: [14, 8, 34] })
        scene.view("cabin", { from: [22, 9, 14], toward: [48, 7, 32] })
        scene.view("valley", { from: [34, 16, 52], toward: [48, 9, 36] })
        scene.view("yard from the porch", { from: [43, 2.6, 26], toward: [14, 3, 34] })
    },
})
