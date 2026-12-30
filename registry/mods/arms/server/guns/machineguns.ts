// Machine guns: rifle rounds that keep coming, from guns too heavy to run with.
import { all, block, curved, disc, plate, ribs, rod, taper, trigger, tube } from "../draw"
import { beech, blackSteel, brass, bright, olive, parkerized, polymer, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const HEARD = { sound: "arms:machine_gun", reloadSound: "arms:belt", action: "auto" } as const
/** Legs folded back under the barrel, hinged at `x`. */
const bipod = (x: number, y: number, long = 24, m: ArtMaterial = steel) => all(rod([x, y, 1], [x - long, y - 1.4, 1.8], 0.55, m), rod([x, y, -1], [x - long, y - 1.4, -1.8], 0.55, m), block([x - 1, x + 1], [y - 0.6, y + 1.4], 3.4, m))
/** A belt coming up into its left side from a box, its links and brass. */
const belt = (x: number, y: number, box: ArtMaterial, deep = 9) => ({
    shape: all(block([x, x + 11], [y - deep, y - 1], [-8, -1.6], box, 0.4), ...[0, 1, 2, 3].map(i => rod([x + 2, y - 1 + i * 1.1, -4.6 + i * 0.7], [x + 8, y - 1 + i * 1.1, -4.6 + i * 0.7], 0.45, brass))),
    by: [0, -14, -4],
} as const)

gun("bar", {
    called: "BAR M1918",
    body: all(
        plate([[0, -13.4], [0, -2.6], [26, -2.2], [36, -3], [36, -6], [32, -8.4], [28, -7], [18, -7.4]], 4, walnut, 1), block([-0.8, 0.4], [-13.4, -2.6], 4, steel), block([34, 62], [-4.6, 1.6], 3.6, parkerized, 0.6), block([62, 86], [-4.4, 0.4], 4.6, walnut, 1), tube([62, 120], 0, 1.1, parkerized), tube([86, 104], -2.6, 0.8, parkerized),
        tube([114, 121], 0, 1.4, parkerized), trigger([37, 44], -4.8, 3.2, parkerized, bright), block([36, 38], [1.6, 3.4], 1.6, blackSteel), block([111, 112], [1, 3.4], 0.8, blackSteel), bipod(110, -1.4, 26, parkerized),
    ),
    moving: { slide: { shape: all(block([48, 56], [-0.2, 1.2], [0.8, 2], bright), rod([52, -1.8, -1.8], [52, -1.8, -3.6], 0.5, bright)), by: [-8, 0] }, magazine: { shape: plate([[47, -4.4], [53.6, -4.4], [54, -15], [47.4, -15]], 2.4, blackSteel), by: [0, -14] } },
    hold: { carry: "long", grip: [32, -6.4], support: [74, -4.2], sight: 3.4 },
    gun: { ...ROUNDS.springfield, sound: "arms:battle_rifle", reloadSound: "arms:magazine", action: "auto", speed: 853, rate: 8.5, magazine: 20, reload: 2.5, kg: 8.8, spread: 0.25 },
})

// its curved magazine stood in the top, its sights set off to the left
gun("bren", {
    called: "Bren",
    body: all(
        plate([[0, -11], [0, 0.6], [22, -0.4], [28, -1], [28, -5], [20, -5]], 4, walnut, 1), block([-0.8, 0.4], [-11, 0.6], 4, steel), block([26, 62], [-4.4, 1.4], 3.6, steel, 0.5), plate([[28, -4.4], [32.6, -4.4], [30.6, -13], [26, -12.2]], 2.8, walnut, 0.8), trigger([33, 39.4], -4.4, 3.2, steel, bright),
        tube([62, 104], 0.4, 1.35, steel), tube([62, 92], -2.4, 0.95, steel), taper([104, 115], 0.4, 1.3, 2, steel), rod([64, 2, 0], [66, 5, 0], 0.5, steel), rod([66, 5, 0], [76, 5, 0], 0.9, walnut), bipod(92, -2.4, 26), block([34, 35.4], [1.4, 4], [-3, -1.8], blackSteel), block([99, 100], [1.6, 4], [-3, -1.8], blackSteel), block([98.6, 100.4], [0.6, 1.8], [-3, 0], steel),
    ),
    moving: { slide: { shape: all(rod([46, 0, 1.8], [46, 0, 4], 0.5, bright), block([42, 47], [-0.8, 0.6], [1.4, 2.1], bright)), by: [-9, 0] }, magazine: { shape: curved([76, 0], 24, 5, 140, 177, 2.4, blackSteel), by: [-2, 15] } },
    hold: { carry: "long", grip: [29.4, -8], support: [70, 5], sight: 4 },
    gun: { ...ROUNDS.british303, ...HEARD, reloadSound: "arms:magazine", speed: 744, rate: 8.5, magazine: 30, reload: 2.5, kg: 10.3, spread: 0.2 },
})


// twenty rounds a second: heard as one sound
gun("mg42", {
    called: "MG 42",
    body: all(
        plate([[0, -8.4], [-0.6, 2.4], [6, 2], [20, 0.8], [26, 0.8], [26, -2.6], [18, -3.4], [6, -5.4]], 4, beech, 0.9), block([24, 62], [-3, 2], 4, steel, 0.6), plate([[34, -3], [38.6, -3], [36.4, -12], [32, -11.4]], 2.8, polymer, 0.8), trigger([38.8, 45], -3, 3.2, steel, bright),
        block([62, 112], [-2.2, 2.2], 3.6, steel, 0.8), ...Array.from({ length: 7 }, (_, i) => block([64.6 + i * 6.6, 68.6 + i * 6.6], [-0.8, 0.9], 4.4, blackSteel)), tube([112, 121], 0, 1, steel), tube([117, 122], 0, 1.8, steel),
        block([60, 68], [2, 3], 1.8, blackSteel), block([60, 61], [3, 4.4], 1.8, blackSteel), block([109, 110], [2.2, 4.4], 0.8, blackSteel), bipod(108, -2.6, 28), block([44, 58], [2, 3], 3.4, steel, 0.4),
    ),
    moving: { slide: { shape: rod([44, -1, 2], [44, -1, 4.4], 0.6, bright), by: [-9, 0] }, magazine: { shape: all(disc([52, -4], 5, 6, steel), disc([52, -4], 1.4, 6.8, blackSteel), block([49, 55], [-1.4, 1], [-3, 2.4], brass)), by: [0, -14, -4] } },
    hold: { carry: "long", grip: [35.4, -7.6], support: [70, -3], sight: 4.3 },
    gun: { ...ROUNDS.mauser792, ...HEARD, speed: 740, rate: 20, magazine: 50, reload: 3.4, kg: 11.6, spread: 0.45 },
})

gun("m60", {
    called: "M60",
    body: all(
        plate([[0, -9], [0, 1.4], [22, 1.6], [24, -3], [16, -4]], 3.8, polymer, 0.9), block([22, 56], [-3.4, 1.8], 3.8, blackSteel, 0.6), block([36, 56], [1.6, 3], 3.8, blackSteel, 0.5), plate([[26, -3.4], [31, -3.4], [29, -12.4], [24.4, -11.6]], 2.8, polymer, 0.8), trigger([31, 37.4], -3.4, 3.4, blackSteel, steel),
        block([56, 82], [-4.4, 1.4], 4.8, polymer, 1), ribs([58, 80], [-3, 0], 5.4, 6, blackSteel), tube([82, 108], 0, 1.2, blackSteel), tube([82, 98], -2.4, 1.1, blackSteel), tube([104, 110], 0, 1.6, blackSteel), rod([62, 1.6, 0], [64, 5, 0], 0.5, blackSteel), rod([64, 5, 0], [74, 5, 0], 0.7, blackSteel),
        bipod(101, -1.4, 22, blackSteel), block([54, 55.4], [3, 4.8], 1.6, blackSteel), block([101, 102], [1, 4.8], 0.8, blackSteel),
    ),
    moving: { slide: { shape: rod([48, -0.6, 1.9], [48, -0.6, 4.4], 0.6, bright), by: [-9, 0] }, magazine: belt(40, -0.4, olive) },
    hold: { carry: "long", grip: [28, -8], support: [68, -4], sight: 4.7 },
    gun: { ...ROUNDS.nato762, ...HEARD, speed: 853, rate: 9.2, magazine: 100, reload: 4, kg: 10.5, spread: 0.35 },
})

// an AK's works turned over, its stock a skeleton
gun("pkm", {
    called: "PKM",
    body: all(
        plate([[0, -9.6], [0, 0.6], [24, 1], [24, -3], [20, -3.6], [18, -1.4], [5, -1.8], [6, -6.4], [16, -4.4], [18, -5.4]], 3.4, beech, 0.6), block([23, 58], [-3.4, 1.6], 3.6, steel, 0.6), block([34, 56], [1.6, 2.8], 3.6, steel, 0.4), plate([[26, -3.4], [30.6, -3.4], [28.4, -11.6], [24, -11]], 2.8, beech, 0.8), trigger([30.8, 37], -3.4, 3.2, steel, bright),
        tube([58, 114], 0.6, 1.1, steel), tube([58, 90], -2, 0.9, steel), tube([110, 119], 0.6, 1.5, steel), rod([62, 1.4, 0], [64, 5, 0], 0.5, steel), rod([64, 5, 0], [74, 5, 0], 0.9, beech), bipod(90, -1.6, 24), block([57, 58.4], [2.4, 4.6], 1.6, blackSteel), block([112, 113], [1.6, 4.6], 0.8, blackSteel),
    ),
    moving: { slide: { shape: rod([46, -0.8, 1.8], [46, -0.8, 4.2], 0.6, bright), by: [-9, 0] }, magazine: { shape: all(block([39, 52], [-13, -3.4], 4.8, olive, 0.5), rod([42, 1, 2], [50, 1, 2], 0.5, brass)), by: [0, -14] } },
    hold: { carry: "long", grip: [27.6, -7.4], support: [56, -7], sight: 4.5 },
    gun: { ...ROUNDS.russian54, ...HEARD, speed: 825, rate: 10.8, magazine: 100, reload: 3.8, kg: 7.5, spread: 0.35 },
})

gun("m249", {
    called: "M249",
    body: all(
        plate([[0, -9.4], [0, 1.6], [6, 1.6], [22, 0.8], [23, -3], [14, -3.4]], 3.4, polymer, 0.8), block([22, 54], [-3.4, 1.6], 3.6, blackSteel, 0.6), block([36, 52], [1.6, 3], 3.4, blackSteel, 0.4), plate([[26.4, -3.4], [31, -3.4], [28.8, -12], [24.4, -11.2]], 2.8, polymer, 0.8), trigger([31.2, 37.4], -3.4, 3.4, polymer, steel),
        block([54, 72], [-4.2, 0.6], 4.2, polymer, 0.9), ribs([55.4, 71], [-3, -1], 4.8, 4, blackSteel), tube([54, 98], 0.4, 1, blackSteel), tube([72, 84], -2, 0.9, blackSteel), tube([97, 103], 0.4, 1.35, blackSteel), rod([58, 1.4, 1], [60, 4.6, 2], 0.45, blackSteel), rod([60, 4.6, 2], [68, 4.6, 2], 0.7, polymer), bipod(84, -1.8, 22, blackSteel),
        block([50, 51.4], [3, 4.6], 1.6, blackSteel), block([92, 93], [1.2, 4.6], 0.8, blackSteel),
    ),
    moving: { slide: { shape: rod([44, -0.8, 1.8], [44, -0.8, 4.2], 0.6, bright), by: [-8, 0] }, magazine: { shape: all(block([39, 51], [-12, -3.6], 5.4, polymer, 0.8), ...[0, 1, 2].map(i => rod([41, -2.6 + i * 1.1, -2.6], [47, -2.6 + i * 1.1, -2.6], 0.4, brass))), by: [0, -14] } },
    hold: { carry: "long", grip: [28, -7.6], support: [63, -4], sight: 4.5 },
    gun: { ...ROUNDS.nato556, ...HEARD, speed: 915, rate: 13.3, magazine: 200, reload: 4.2, kg: 7.5, spread: 0.35 },
})

// six barrels spun by a motor: a second to come up to speed, then fifty a second
gun("m134", {
    called: "M134 minigun",
    body: all(
        tube([22, 44], 0, 4.4, blackSteel), tube([14, 23], 0, 3.2, steel), block([24, 40], [-7, -3], 5, blackSteel, 0.8), tube([43, 46], 0, 5, steel), block([4, 16], [-2, 2], 3, blackSteel, 0.5), rod([6, 1], [6, 8], 0.8, steel), rod([6, 8], [22, 8], 0.9, polymer), rod([22, 8], [24, 4], 0.8, steel),
        rod([8, -2], [6, -10], 1.3, polymer), block([26, 38], [-13, -7], 5.6, olive, 0.5), rod([46, -4], [54, -10], 0.7, steel), rod([54, -10], [54, -14], 1.2, polymer), block([26, 36], [2.4, 4.4], [2.4, 5.2], steel, 0.4),
    ),
    moving: {
        spinner: { shape: all(...Array.from({ length: 6 }, (_, i) => i * Math.PI / 3).map(a => tube([44, 100], Math.sin(a) * 2.9, 0.9, steel, Math.cos(a) * 2.9)), tube([62, 64], 0, 4, blackSteel), tube([92, 95], 0, 4, blackSteel)), about: [70, 0], turn: [60, 0, 0] },
        magazine: { shape: all(block([40, 52], [-15, -7.4], [-4, 4], olive, 0.5), ...[0, 1, 2, 3].map(i => rod([42, -6.8 + i * 1.2, -3.4], [48, -6.8 + i * 1.2, -3.4], 0.45, brass))), by: [0, -16] },
    },
    hold: { carry: "long", grip: [7, -7], support: [54, -12], sight: 9 },
    gun: { ...ROUNDS.nato762, ...HEARD, speed: 853, rate: 50, magazine: 500, reload: 5.5, kg: 39, spread: 0.8, spin: 0.7 },
})
