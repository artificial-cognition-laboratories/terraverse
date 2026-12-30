// Assault and battle rifles, from the cold war on.
import { all, block, curved, plate, ribs, rod, trigger, tube } from "../draw"
import { beech, blackSteel, bright, drab, lens, polymer, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const HEARD = { sound: "arms:carbine", reloadSound: "arms:magazine", action: "auto" } as const
/** A raked pistol grip under `x`. */
const grip = (x: number, top: number, m: ArtMaterial, long = 9, w = 2.8) => plate([[x, top], [x + 4.6, top], [x + 2.2, top - long - 0.8], [x - 2, top - long]], w, m, 0.7)
/** A straight or slightly curved box, cut at an angle at the foot. */
const box = (x: number, w: number, top: number, long: number, lean: number, m: ArtMaterial = blackSteel, thick = 2.2) => ({
    shape: plate([[x, top], [x + w, top], [x + w + lean * 0.35, top - long * 0.5], [x + w + lean, top - long + lean * 0.3], [x + lean, top - long], [x + lean * 0.3, top - long * 0.5]], thick, m), by: [lean, -long] } as const)
/** A bolt seen through its port, no handle on it. */
const port = (x: number, y: number, z = 1.9) => ({ shape: block([x, x + 5.6], [y, y + 1.3], [0.8, z], bright), by: [-5, 0] } as const)

gun("ak47", {
    called: "AK-47",
    body: all(
        plate([[0, -9.6], [0, 0], [22, -0.6], [24, -1], [24, -4.6], [20, -4.6]], 3.8, beech, 0.8), block([-0.7, 0.3], [-9.6, 0], 3.8, steel), block([23, 50], [-4.4, 0.2], 3.4, steel), block([24, 47], [0.2, 2.2], 3, steel, 1), ribs([28, 44], [1.4, 2.2], 3, 5, blackSteel),
        grip(25.4, -4.4, beech), trigger([30, 36], -4.4, 3.2, steel, bright), block([48, 52], [0.2, 3], 2.6, steel), block([48, 54], [3, 3.9], 1.6, blackSteel), block([51, 66], [-3.8, -0.2], 4.2, beech, 0.9), block([52, 66], [0.6, 3.2], 3.2, beech, 0.8),
        tube([50, 86], 0, 0.85, steel), tube([64, 74], 2.2, 0.85, steel), block([72, 74.4], [-0.9, 3], 2.2, steel), block([80, 82.4], [-1, 2.4], 1.8, steel), block([80.8, 81.6], [2.4, 4.4], 0.8, blackSteel), tube([84, 87], 0, 1.15, steel), rod([54, -1.6], [83, -1.6], 0.3, steel),
    ),
    moving: { slide: { shape: all(block([35, 46], [-0.4, 0.9], [0.4, 1.9], bright), rod([43.6, 0.4, 1.6], [43.6, 0.4, 4], 0.45, bright)), by: [-9, 0] }, magazine: { shape: curved([65.4, -3], 24, 5, 180, 222, 2.4, steel), by: [3, -14] } },
    hold: { carry: "long", grip: [27, -8], support: [58, -3], sight: 4 },
    gun: { ...ROUNDS.russian39, ...HEARD, sound: "arms:assault", speed: 715, rate: 10, magazine: 30, reload: 2.3, kg: 4.3, spread: 0.3 },
})

/** What the M16 and M4 share: its receiver, grip, guard, magazine well and the charging handle at the back. */
const ar15 = all(
    block([22, 42], [-3.4, 1.6], 2.8, blackSteel, 0.5), block([35, 42], [-6.6, -3], 3, blackSteel, 0.3), grip(24.4, -3.4, polymer), trigger([29, 35], -3.4, 3.4, blackSteel, steel), block([20, 23], [0.6, 1.5], 2.6, blackSteel), block([26, 28], [-0.6, 0.6], [1, 2.2], steel),
)
gun("m16a1", {
    called: "M16A1",
    body: all(
        ar15, plate([[0, -10.4], [0, 1.2], [22, 1.2], [22, -2], [16, -3]], 3.4, polymer, 0.6), plate([[24, 1.6], [27, 5.4], [38, 5.4], [39, 4.2], [28, 4.2], [26.6, 1.6]], 1.6, blackSteel), block([24.6, 26.4], [3.6, 6.2], 1.6, blackSteel), block([37.6, 39], [1.4, 5.4], 1.6, blackSteel),
        plate([[42, -3], [42, 3], [71, 2], [71, -2]], 4, polymer, 1.2), ribs([45, 69], [2, 2.6], 1.8, 8, blackSteel), tube([71, 98], 0, 0.85, steel), plate([[71, 0], [75.4, 0], [73.6, 5.6], [72.4, 5.6]], 1, blackSteel), tube([95, 99], 0, 1.1, steel),
    ),
    moving: { slide: port(34, -0.6, 1.7), magazine: box(36, 5.4, -5, 11, 0.6) },
    hold: { carry: "long", grip: [26, -7.6], support: [56, -2.4], sight: 5.9 },
    gun: { ...ROUNDS.nato556, ...HEARD, speed: 990, rate: 12.5, magazine: 20, reload: 1.9, kg: 3, spread: 0.18 },
})
gun("m4a1", {
    called: "M4A1",
    body: all(
        ar15, tube([8, 24], 0, 1.4, blackSteel), plate([[0, -9.4], [0, 1.6], [13, 1.6], [13, -1.8], [6, -3]], 3.4, polymer, 0.6), block([24, 41], [1.6, 2.4], 2, blackSteel), ribs([25, 40], [2, 2.8], 2, 6, steel),
        block([42, 60], [-2.6, 2.4], 4.4, blackSteel, 0.4), ribs([43, 60], [2.4, 3], 2, 7, steel), ribs([43, 60], [-1, 1], 5, 6, steel), tube([60, 82], 0, 0.85, steel), plate([[62, 0], [66, 0], [64.6, 5.4], [63.4, 5.4]], 1, blackSteel), tube([79, 83], 0, 1.1, steel),
        block([26, 32], [2.4, 3.4], 2, blackSteel), tube([25.4, 33], 5, 1.7, blackSteel), tube([25, 25.8], 5, 1.2, lens), tube([32.6, 33.4], 5, 1.2, lens),
    ),
    moving: { slide: port(34, -0.6, 1.7), magazine: box(36, 5.4, -5, 15, 2) },
    hold: { carry: "long", grip: [26, -7.6], support: [53, -3], sight: 5 },
    gun: { ...ROUNDS.nato556, ...HEARD, speed: 880, rate: 13.5, magazine: 30, reload: 1.9, kg: 3.1, spread: 0.22, zoom: 1.4 },
})

gun("fal", {
    called: "FN FAL",
    body: all(
        plate([[0, -11.4], [0, 0.2], [24, 0.4], [24, -3.4], [17, -4]], 3.6, walnut, 0.8), block([23, 52], [-3, 1.8], 3, steel, 0.6), block([25, 44], [-4.6, -2.6], 2.8, steel, 0.3), grip(26, -4.4, polymer), trigger([31, 37], -4.4, 3.2, steel, bright), block([52, 78], [-2.8, 2], 4, walnut, 1), ribs([56, 76], [-0.6, 0.6], 4.7, 6, blackSteel),
        tube([78, 106], 0, 0.9, steel), tube([78, 86], 2, 0.8, steel), block([84, 87], [-0.8, 3], 1.8, steel), block([85, 86], [3, 4.4], 0.8, blackSteel), tube([99, 109], 0, 1.2, steel), block([25, 27], [1.8, 4], 1.6, blackSteel), rod([46, 1.8, 0], [56, 5.4, 0], 0.4, steel), rod([42, 1.8, 0], [46, 4.8, 0], 0.4, steel),
    ),
    moving: { slide: { shape: all(block([38, 45], [-0.4, 1], [0.8, 1.9], bright), rod([53, 0.8, -1.6], [53, 0.8, -4], 0.5, steel)), by: [-8, 0] }, magazine: box(40, 6.4, -4, 11, 1, steel, 2.6) },
    hold: { carry: "long", grip: [28, -8], support: [64, -2.8], sight: 4 },
    gun: { ...ROUNDS.nato762, ...HEARD, sound: "arms:battle_rifle", speed: 840, action: "semi", rate: 7, magazine: 20, reload: 2.1, kg: 4.3, spread: 0.12 },
})

// a bullpup: its magazine behind the grip, clear so you see what's left
const smoked = art.material({ matter: "glass", base: ["#3a3c34", "#565a4c", "#747a68"], rough: 0.3 })
gun("aug", {
    called: "Steyr AUG",
    body: all(
        plate([[0, -9], [0, 1.6], [34, 1.8], [46, 1], [46, -2], [40, -3.4], [40, -10], [36, -10.4], [34.4, -6], [28, -6], [24, -5], [10, -5.6], [4, -9.4]], 4, drab, 1), plate([[34, -4], [39, -4], [38, -13], [33.4, -12.4]], 3, drab, 0.7), rod([40, -10], [48, -3], 0.8, drab),
        block([26, 48], [1, 2.6], 3, blackSteel, 0.4), tube([46, 74], 0, 0.95, steel), tube([72, 78], 0, 1.2, steel), tube([26, 44], 5.4, 1.5, blackSteel), block([30, 32], [2.4, 4.4], 1.6, blackSteel), block([39, 41], [2.4, 4.4], 1.6, blackSteel), tube([25.4, 26.2], 5.4, 1, lens), tube([43.8, 44.6], 5.4, 1.1, lens), block([52, 56], [-2, 1.4], 2.6, blackSteel, 0.3), rod([54, -1.6], [53, -10], 1.2, drab), block([35, 36], [-7, -5], 0.8, blackSteel),
    ),
    moving: { slide: port(14, -0.6, 2.2), magazine: box(16, 6, -4, 13, 3, smoked, 2.6) },
    hold: { carry: "long", grip: [36, -9], support: [53.4, -7], sight: 5.4 },
    gun: { ...ROUNDS.nato556, ...HEARD, speed: 970, rate: 11.7, magazine: 30, reload: 2.2, kg: 3.6, spread: 0.18, zoom: 1.6 },
})

// a carry handle that's its sight, the whole length of it moulded
gun("g36", {
    called: "G36",
    body: all(
        plate([[0, -10], [0, 0.6], [4, 1.4], [22, 1.4], [22, -1], [8, -1.4], [6, -5.4], [20, -3.6], [22, -5]], 3.2, polymer, 0.6), block([22, 50], [-3.6, 2], 3.6, polymer, 0.8), grip(25.4, -3.6, polymer), trigger([30.6, 36.8], -3.6, 3.4, polymer, steel), block([50, 76], [-3.2, 2], 4, polymer, 1), ribs([53, 74], [-0.8, 0.8], 4.7, 6, blackSteel),
        plate([[24, 2], [27, 7], [49, 7], [52, 5.4], [52, 2], [49.6, 2], [48, 5], [29, 5], [27, 2]], 2, polymer), tube([24, 36], 7.4, 1.2, blackSteel), tube([23.4, 24.2], 7.4, 0.9, lens), tube([76, 95], 0, 0.85, steel), tube([91, 96], 0, 1.15, steel),
    ),
    moving: { slide: port(36, -0.8, 2.2), magazine: { shape: curved([80, -3], 38, 6, 180, 203, 2.4, smoked), by: [3, -14] } },
    hold: { carry: "long", grip: [27, -7.6], support: [62, -3.2], sight: 7.4 },
    gun: { ...ROUNDS.nato556, ...HEARD, speed: 920, rate: 12.5, magazine: 30, reload: 1.9, kg: 3.6, spread: 0.2, zoom: 1.5 },
})
