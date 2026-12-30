// Rifles of the world wars: full-power rounds from a long barrel, a clip at a time; and the first that fired themselves.
import { all, ball, block, bow, curved, disc, plate, ribs, rod, taper, trigger, tube, type P } from "../draw"
import { beech, blackSteel, bright, parkerized, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const BOLT = { sound: "arms:rifle", reloadSound: "arms:bolt", action: "bolt" } as const
/** A bolt and its handle, bent down or straight out, at `x`. */
const bolt = (x: number, bent: boolean) => ({
    shape: all(tube([x - 7, x + 9], 0, 0.95, bright), bent ? all(rod([x, 0, 0.6], [x - 0.6, -2, 3.4], 0.45, bright), ball([x - 0.8, -2.8, 4], 0.95, bright)) : all(rod([x, 0, 0.6], [x, -0.2, 4.6], 0.5, bright), ball([x, -0.2, 5.4], 0.95, bright))),
    by: [-9, 0], about: [x + 1, 0], turn: [-70, 0, 0],
} as const)
/** A stock with a wrist, from the butt to `to`. */
const butt = (to: number, drop: number, wood: ArtMaterial, w = 4.2) => {
    const points: readonly P[] = [[0, -drop - 10.4], [0, -drop], [24, -2.2], [32, -3], [to, -2.4], [to, -5], [34, -6.2], [31, -7], [28, -6.4], [22, -6]]
    return all(plate(points, w, wood, 1), block([-0.8, 0.4], [-drop - 10.4, -drop], w, steel))
}

gun("kar98k", {
    called: "Karabiner 98k",
    body: all(
        butt(36, 1.4, walnut), disc([11, -6.4], 1.3, 4.8, steel), block([34, 87], [-4.6, -0.4], 4, walnut, 0.9), block([46, 90], [-0.4, 1.3], 3, walnut, 0.7),
        block([34, 54], [-1.8, 0.9], 3.2, steel, 0.6), taper([54, 105], 0, 1.3, 0.85, steel), block([68, 70], [-4.8, 1.8], 4.8, steel), block([85.5, 88], [-4.8, 1.8], 4.8, steel), block([42, 53], [-5.8, -4.4], 2.6, steel),
        trigger([35.4, 42.4], -4.6, 3.2, steel, bright), block([56, 63], [1.2, 2.2], 1.8, blackSteel), block([56, 57], [2.2, 3], 1.8, blackSteel), block([102, 103.6], [0.8, 3], 0.8, blackSteel), tube([88, 100], -1.9, 0.45, steel),
    ),
    moving: { bolt: bolt(39, true) },
    hold: { carry: "long", grip: [31, -5], support: [60, -4], sight: 3 },
    gun: { ...ROUNDS.mauser792, ...BOLT, speed: 760, rate: 0.85, magazine: 5, reload: 2.6, kg: 3.9, spread: 0.08 },
})

// the longest of them, its bolt handle straight out
gun("mosin_nagant", {
    called: "Mosin–Nagant M91/30",
    body: all(
        butt(36, 1.6, beech, 4), block([34, 108], [-4.2, -0.4], 3.8, beech, 0.9), block([50, 108], [-0.4, 1.2], 3, beech, 0.7), block([34, 54], [-1.6, 0.9], 3.2, steel, 0.6), taper([54, 123], 0, 1.25, 0.85, steel),
        plate([[41, -4.2], [51, -4.2], [49.4, -7.8], [44, -7]], 2.2, steel), trigger([35.4, 41.6], -4.4, 3, steel, bright), block([70, 71.6], [-4.4, 1.6], 4.4, steel), block([96, 97.6], [-4.4, 1.6], 4.4, steel),
        block([57, 65], [1.2, 2.2], 1.8, blackSteel), block([57, 58], [2.2, 3], 1.8, blackSteel), block([119.6, 121], [0.8, 3], 0.8, blackSteel), bow([120.4, 2.4], 1.3, 0.35, 0, 360, steel), tube([108, 121], -1.7, 0.4, steel),
    ),
    moving: { bolt: bolt(40, false) },
    hold: { carry: "long", grip: [31, -5], support: [62, -3.8], sight: 3 },
    gun: { ...ROUNDS.russian54, ...BOLT, speed: 865, rate: 0.75, magazine: 5, reload: 2.7, kg: 4, spread: 0.09 },
})

// ten in it, wood to the muzzle, and the quickest bolt of the war
gun("lee_enfield", {
    called: "Lee–Enfield No. 4",
    body: all(
        plate([[0, -12], [0, -1.8], [24, -2.4], [31, -3], [31, -7.4], [27, -9.4], [24, -6.8], [20, -6.6]], 4.2, walnut, 1), block([-0.8, 0.4], [-12, -1.8], 4.2, steel), block([33, 102], [-4.4, -0.4], 4, walnut, 0.9), block([54, 102], [-0.4, 1.5], 3.2, walnut, 0.7),
        block([31, 55], [-3.4, 1], 3.2, steel, 0.6), tube([102, 112.8], 0, 0.95, steel), block([102, 105], [-3.6, 2], 3.6, steel), block([78, 80], [-4.6, 1.8], 4.6, steel), trigger([34, 41], -4.6, 3, steel, bright),
        block([32, 33.4], [1, 3.4], 1.8, blackSteel), block([108, 109], [0.8, 3.2], 0.8, blackSteel), block([107, 110], [0.8, 2.6], [1, 1.8], blackSteel), block([107, 110], [0.8, 2.6], [-1.8, -1], blackSteel),
    ),
    moving: { bolt: bolt(37, true), magazine: { shape: plate([[43, -4], [53, -4], [53.4, -8.8], [43.6, -10]], 2.4, blackSteel), by: [0, -10] } },
    hold: { carry: "long", grip: [28, -6], support: [62, -4], sight: 3.3 },
    gun: { ...ROUNDS.british303, ...BOLT, speed: 744, rate: 1.15, magazine: 10, reload: 2.7, kg: 4.1, spread: 0.1 },
})

// eight, as fast as it's pulled, and a ping when they're gone
gun("m1_garand", {
    called: "M1 Garand",
    body: all(
        butt(38, 2, walnut, 4.4), block([36, 82], [-4.4, -0.6], 4.4, walnut, 1), block([58, 98], [-0.6, 1.3], 3.6, walnut, 0.8), block([84, 98], [-3.4, -0.4], 3.6, walnut, 0.8), block([37, 58], [-3, 1], 3.4, parkerized, 0.6), taper([58, 110], 0, 1.2, 0.95, parkerized), tube([98, 106], -2, 0.9, parkerized),
        block([82, 84], [-3.6, 1.6], 4, parkerized), trigger([38, 45], -4.6, 3.2, parkerized, bright), block([38, 41], [1, 2.4], 2.4, parkerized), block([39, 40], [2.4, 3.4], 1.6, blackSteel), block([104, 105.4], [0.9, 3.3], 0.8, blackSteel), block([103.6, 106], [0.9, 2.4], 2.4, parkerized),
    ),
    moving: { slide: { shape: all(block([42, 52], [-0.2, 1.4], [0.4, 1.9], bright), rod([51, 0.4, 1.8], [51, 0.8, 4], 0.5, parkerized), block([52, 74], [-1.4, -0.6], [1.8, 2.6], parkerized)), by: [-9, 0] } },
    hold: { carry: "long", grip: [31, -5.4], support: [64, -4], sight: 3.4 },
    gun: { ...ROUNDS.springfield, sound: "arms:battle_rifle", reloadSound: "arms:magazine", speed: 853, action: "semi", rate: 4.5, magazine: 8, reload: 1.8, kg: 4.3, spread: 0.12 },
})

gun("m1_carbine", {
    called: "M1 Carbine",
    body: all(
        butt(34, 1.6, walnut, 3.6), block([32, 66], [-4, -0.6], 3.8, walnut, 0.9), block([50, 66], [-0.6, 1.2], 3.2, walnut, 0.7), block([33, 50], [-1.4, 1], 2.8, parkerized, 0.7), tube([50, 90], 0, 0.95, parkerized), tube([66, 72], -1.8, 0.6, parkerized), block([66, 68], [-3.4, 1.6], 3.4, parkerized),
        trigger([34, 40], -4, 3, parkerized, bright), block([34, 36], [1, 3], 1.6, blackSteel), block([87, 88], [0.8, 3], 0.8, blackSteel), block([86.4, 88.6], [0.8, 2.2], 2.4, parkerized),
    ),
    moving: { slide: { shape: all(block([37, 45], [-0.2, 1.2], [0.4, 1.7], bright), rod([45, 0.2, 1.6], [45, 0.6, 3.6], 0.45, parkerized)), by: [-6, 0] }, magazine: { shape: plate([[41, -3.8], [44.6, -3.8], [45, -11], [41.4, -11]], 1.8, blackSteel), by: [0, -9] } },
    hold: { carry: "long", grip: [30, -5], support: [57, -3.6], sight: 3 },
    gun: { ...ROUNDS.carbine30, sound: "arms:carbine", reloadSound: "arms:magazine", speed: 607, action: "semi", rate: 6, magazine: 15, reload: 1.7, kg: 2.4, spread: 0.3 },
})

// the first assault rifle: a shorter round, a curved thirty, either way of firing it
gun("stg44", {
    called: "StG 44",
    body: all(
        plate([[0, -10], [0, 0.6], [20, 0.8], [25, 0], [25, -3.4], [18, -4.6]], 3.8, beech, 0.9), block([-0.8, 0.3], [-10, 0.6], 3.8, steel), block([24, 54], [-3.4, 1.6], 3.2, steel, 0.7), block([25, 42], [-5, -3], 2.8, steel, 0.3), ribs([30, 50], [0.8, 1.6], 3.6, 4, blackSteel),
        plate([[27, -4.8], [32, -4.8], [30, -13.4], [25.4, -12.6]], 2.8, beech, 0.8), trigger([32, 38], -4.8, 3.2, steel, bright), block([54, 73], [-3, 0.8], 3.6, steel, 0.8), ribs([56, 72], [-2, -0.6], 4.2, 5, blackSteel), tube([54, 86], 2.2, 0.8, steel), tube([73, 94], 0, 0.95, steel), tube([91, 94], 0, 1.2, steel),
        block([84, 87], [-0.8, 3], 1.8, steel), block([85, 86], [3, 5], 0.8, blackSteel), bow([85.4, 4.2], 1.4, 0.35, 0, 180, steel), block([47, 53], [1.6, 3.4], 1.8, blackSteel), block([47, 48], [3.4, 4.6], 1.8, blackSteel), block([43.4, 49], [-6, -3], 3, steel, 0.3),
    ),
    moving: { slide: { shape: all(rod([45, 0.8, -1], [45, 0.8, -4], 0.5, bright), block([37, 45], [-0.6, 0.8], [1, 1.9], bright)), by: [-8, 0] }, magazine: { shape: curved([75.6, -4], 29.6, 4.4, 180, 218, 2.2, steel), by: [2, -16] } },
    hold: { carry: "long", grip: [29, -8.4], support: [62, -3], sight: 4.6 },
    gun: { ...ROUNDS.kurz, sound: "arms:assault", reloadSound: "arms:magazine", speed: 685, action: "auto", rate: 9, magazine: 30, reload: 2.2, kg: 5.1, spread: 0.3 },
})
