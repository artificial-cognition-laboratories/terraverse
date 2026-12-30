// Plate: shaped sheets riveted and strapped over the body, each lame overlapping the next, and mail or padding in the gaps.
import { rivet as stud, round, sheet, type Fitted } from "../draw"
import { smooth, type Construction, type Kit } from "../looks"

const rivet = (k: Kit, x: number, y: number, z: number) => stud(k.trim, x, y, z)

const helm = (k: Kit): Fitted => ({
    head: shape.union(
        // the skull, with a slot for the eyes and the dark behind it
        sheet([-5, 5], [-0.5, 9], [-5, 5], k.main, 2.25).cut(sheet([-4, 4], [3.5, 5], [4, 7], k.main)),
        sheet([-4.5, 4.5], [3, 5.5], [4, 4.5], k.dark),
        // a comb from the brow over to the nape
        sheet([-0.5, 0.5], [8.5, 10], [-4, 4], k.main, 0.3),
        sheet([-0.5, 0.5], [6, 9.5], [-5.5, -4], k.main, 0.3),
        // the brow, turned out over the eyes, and its rim
        sheet([-5, 5], [5, 6], [4, 5.5], k.main, 0.2),
        sheet([-0.5, 0.5], [5, 8.5], [4.5, 6], k.trim),
        // the visor, drawn forward to a keel, breathing on its right
        sheet([-4.5, 4.5], [0, 3.5], [4, 5.5], k.main, 0.4),
        sheet([-3, 3], [0, 3], [5, 6.5], k.main, 0.4),
        sheet([-1, 1], [0.5, 3], [6, 7], k.main, 0.3),
        ...[0.5, 1.5, 2.5].map(y => sheet([1.5, 2.5], [y, y + 0.5], [6, 7], k.dark)),
        // pivots, and the nape's flare
        shape.cylinder({ at: [0, 4, 0.5], r: 1, h: 11, axis: "x", material: k.trim }),
        sheet([-5, 5], [-1, 0.5], [-6, -3.5], k.main, 0.3),
    ),
})

const cuirass = (k: Kit): Fitted => ({
    chest: shape.union(
        sheet([-4.5, 4.5], [0, 8], [-2.5, 2.5], k.main, 0.5),
        // the arming collar, closing the neck
        sheet([-4, 4], [8, 8.5], [-2, 2], k.strap),
        // the breast, full at the top and keeled, over the plackart at the waist
        sheet([-4, 4], [3, 7.5], [2, 3.5], k.main, 0.75),
        sheet([-2.5, 2.5], [3.5, 7], [3, 4], k.main, 0.5),
        sheet([-3.5, 3.5], [0, 3], [2, 3], k.main, 0.3),
        sheet([-0.5, 0.5], [0.5, 6.5], [3, 4.5], k.main, 0.25),
        sheet([-3.5, 3.5], [7, 7.5], [2.5, 3.5], k.trim),
        ...[-3, 3].map(x => rivet(k, x + 0.25, 2.25, 3.25)),
        // the back plate, its shoulder blades and the straps across it
        sheet([-3.5, -0.5], [3.5, 7], [-3, -2], k.main, 0.3),
        sheet([0.5, 3.5], [3.5, 7], [-3, -2], k.main, 0.3),
        sheet([-4.5, 4.5], [1.5, 2.5], [-3, -2], k.strap),
        sheet([-0.5, 0.5], [1.5, 2.5], [-3.5, -2.5], k.trim),
    ),
    // the fauld: lames hung from the waist, each over the next, flaring to the hips
    hips: shape.union(
        sheet([-4.5, 4.5], [3, 4], [-3, 3], k.strap),
        sheet([-1, 1], [3, 4], [2.5, 3.5], k.trim),
        sheet([-4.5, 4.5], [2, 3], [-3, 3], k.main, 0.2),
        sheet([-4.5, 4.5], [1, 2], [-3.5, 3.5], k.main, 0.2),
        sheet([-5, 5], [0, 1], [-3.5, 3.5], k.main, 0.2),
        ...[-3, 3].flatMap(x => [rivet(k, x + 0.25, 1.75, 3.5), rivet(k, x + 0.25, 2.75, 3)]),
    ),
    // the pauldron over the shoulder, two lames under it, and the plate down the arm
    upperArm: round(4,
        sheet([-2, 3], [-1, 1.5], [-3, 3], k.main, 0.75),
        sheet([-2, 3.5], [-1, -0.5], [-3.5, 3.5], k.trim),
        sheet([-2, 3], [-2, -1], [-3, 3], k.main, 0.2),
        sheet([-2, 2.5], [-4.5, -2], [-2.5, 2.5], k.main, 0.2),
        sheet([-0.5, 0.5], [1, 2], [-2.5, 2.5], k.main, 0.2),
    ),
    // the couter: a cup on the elbow, a fin to its outside
    forearm: round(3.5,
        sheet([-2, 2.5], [-1, 1], [-3, 2.5], k.main, 0.5),
        sheet([2, 3], [-1, 1], [-1.5, 1.5], k.main, 0.3),
        rivet(k, 3, 0.25, 0.25),
    ),
})

const cuisses = (k: Kit): Fitted => ({
    // the cuisse round the thigh, a tasset hung over the front of it
    thigh: round(4,
        sheet([-1.5, 2.5], [-5, 0], [-2.5, 2.5], k.main, 0.2),
        sheet([-1.5, 2.5], [-3, 0], [2.5, 3], k.main),
        sheet([-1.5, 2.5], [-3, -2.5], [2.5, 3.5], k.trim),
        sheet([2.5, 3], [-3, 0], [-2, 2], k.main),
        sheet([-1.5, 2.5], [-4, -3.5], [-3, -2], k.strap),
    ),
    // the poleyn on the knee, its wing to the outside
    shin: round(3.5,
        sheet([-1.5, 2.5], [-1.5, 1], [-2.5, 3], k.main, 0.5),
        sheet([-1, 1.5], [-1, 0.5], [2.5, 3.5], k.main, 0.25),
        sheet([2, 3], [-1, 0.5], [-1.5, 1.5], k.main, 0.25),
        rivet(k, 0.25, -0.25, 3.5),
    ),
})

const sabatons = (k: Kit): Fitted => ({
    shin: shape.union(
        // the shin's plate, ridged, strapped behind
        round(3.5,
            sheet([-1.5, 2], [-5, -1.5], [-2.5, 2.5], k.main, 0.2),
            sheet([-0.5, 0.5], [-4.5, -1.5], [2, 3], k.main),
            sheet([-1.5, 2], [-3.5, -3], [-3, -2], k.strap),
        ),
        // the foot: lames to a blunt point, on a leather sole
        sheet([-1.5, 2.5], [-5.5, -4.5], [-2.5, 2.5], k.main, 0.2),
        sheet([-1.5, 2.5], [-5.5, -4.5], [2, 3.5], k.main, 0.2),
        sheet([-1.5, 2], [-5.5, -5], [3, 5], k.main, 0.2),
        sheet([-1.5, 2.5], [-5, -4.5], [2.5, 3], k.trim),
        sheet([-1.5, 2.5], [-6, -5.5], [-2.5, 4], k.strap),
        sheet([-1.5, 2], [-6, -5.5], [4, 5], k.strap),
    ),
})

const gauntlets = (k: Kit): Fitted => ({
    // a cuff flared toward the elbow
    forearm: round(3.5,
        sheet([-2.5, 3], [-2, -1], [-3, 3], k.main, 0.25),
        sheet([-1.5, 2.5], [-4, -2], [-2.5, 2.5], k.main, 0.2),
        sheet([-2.5, 3], [-1.5, -1], [-3, 3], k.trim, 0.2),
    ),
    // a leather glove, plated over the back of the hand and down to the knuckles
    hand: shape.union(
        sheet([-2.5, 2.5], [-2.5, 0.5], [-2.5, 2.5], k.strap, 0.3),
        sheet([1, 3], [-1.5, 0.5], [-2.5, 2.5], k.main, 0.2),
        ...[-2, -0.5, 1, 2].map(z => sheet([1.5, 3], [-2.5, -1.5], [z - 0.5, z + 0.5], k.main)),
    ),
})

export const plate: Construction = {
    made: "plate",
    named: "plate",
    kit: m => ({ main: smooth(m) }),
    pieces: {
        head: { name: "helm", fitted: helm },
        chest: { name: "cuirass", fitted: cuirass },
        legs: { name: "cuisses", fitted: cuisses },
        feet: { name: "sabatons", fitted: sabatons },
        hands: { name: "gauntlets", fitted: gauntlets },
    },
}
