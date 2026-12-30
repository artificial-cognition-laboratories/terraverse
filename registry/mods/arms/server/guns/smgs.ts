// Submachine guns: pistol rounds, fast. Light bullets that don't go far, from guns heavy enough to hold on.
import { all, block, bow, curved, disc, plate, ribs, rod, trigger, tube } from "../draw"
import { beech, blackSteel, brass, bright, parkerized, polymer, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const HEARD = { sound: "arms:smg", reloadSound: "arms:magazine", action: "auto" } as const
/** A straight box magazine hung at `x`, `long` down from `top`. */
const stick = (x: number, w: number, top: number, long: number, lean = 0) => ({
    shape: all(plate([[x, top], [x + w, top], [x + w + lean, top - long], [x + lean, top - long]], 2, blackSteel), block([x + lean - 0.4, x + w + lean + 0.4], [top - long - 0.8, top - long], 2.4, blackSteel)),
    by: [lean * 0.6, -long],
} as const)

gun("thompson", {
    called: "Thompson",
    body: all(
        plate([[0, -14], [0, -4.4], [20, -2.4], [24, -2.4], [24, -5], [18, -6.8]], 3.6, walnut, 0.9), block([-0.8, 0.3], [-14, -4.4], 3.6, steel),
        block([22, 53], [-4.4, 1.4], 3.4, steel, 0.5), plate([[25, -4.4], [30, -4.4], [28.6, -13], [24, -12.4]], 2.8, walnut, 0.8), trigger([30, 36], -4.4, 3.2, steel, bright),
        tube([53, 79], 0, 1.05, steel), ribs([54, 66], [-1.3, 1.3], 2.8, 6, blackSteel), block([56, 72], [-4.2, -1.4], 3.6, walnut, 0.9), tube([78, 84], 0, 1.6, steel), block([79.4, 82.4], [1.2, 2], 1, blackSteel),
        block([24, 26], [1.4, 3.4], 1.6, blackSteel), block([81, 82], [1.6, 3.2], 0.8, blackSteel),
    ),
    moving: { slide: { shape: all(block([39, 43], [1.2, 2.6], 1.6, bright), block([34, 43], [-0.6, 0.8], [0.8, 1.8], bright)), by: [-8, 0] }, magazine: stick(38, 4.2, -3.8, 17) },
    hold: { carry: "long", grip: [27.4, -8], support: [64, -3.4], sight: 3.2 },
    gun: { ...ROUNDS.acp45, ...HEARD, speed: 285, rate: 11.5, magazine: 30, reload: 2, kg: 4.9, spread: 0.7 },
})

// folding stock, no wood at all, a long straight magazine that's also the left hand's grip
gun("mp40", {
    called: "MP 40",
    body: all(
        rod([1, -1.6, 1], [25, -2, 1], 0.5, steel), rod([1, -1.6, -1], [25, -2, -1], 0.5, steel), plate([[-0.6, -9.4], [-0.6, 1], [1.4, 1], [1.6, -9.4]], 3, steel, 0.4),
        tube([23, 49], 0, 1.8, steel), block([24, 46], [-4, -1], 2.6, polymer, 0.5), plate([[25.6, -4], [30.4, -4], [28.4, -12.6], [23.8, -12]], 2.8, polymer, 0.8), trigger([30.4, 36.4], -4, 3.2, steel, bright),
        block([43, 49], [-6.6, -0.6], 2.8, steel, 0.4), tube([49, 72], 0, 0.95, steel), block([50, 70], [-2.2, -1], 1.2, polymer), tube([69, 72], 0, 1.3, steel), block([69.8, 71], [1, 3.4], 0.8, blackSteel), bow([70.4, 2.4], 1.5, 0.4, 0, 180, steel), block([46, 47.4], [1.6, 3.2], 1.6, blackSteel),
    ),
    moving: { slide: { shape: all(rod([38, 0.4, 1.6], [38, 0.4, 4], 0.5, bright), block([33, 42], [-0.5, 0.8], [1.2, 2], bright)), by: [-8, 0] }, magazine: stick(44.2, 3.2, -6, 19) },
    hold: { carry: "long", grip: [27, -7.6], support: [46, -12], sight: 3.2 },
    gun: { ...ROUNDS.para9, ...HEARD, speed: 400, rate: 8.5, magazine: 32, reload: 1.9, kg: 4, spread: 0.7 },
})

// a drum of seventy-one, slots cut in its jacket, a carbine's stock
gun("ppsh41", {
    called: "PPSh-41",
    body: all(
        plate([[0, -13], [0, -2.4], [22, -2], [46, -2], [46, -4.6], [34, -5], [27, -6.4], [20, -6.6]], 4, beech, 1), block([-0.8, 0.3], [-13, -2.4], 4, steel),
        block([26, 52], [-2.2, 1.8], 3.2, steel, 0.9), block([52, 82], [-1.8, 1.6], 2.8, steel, 0.8), ...[54, 60, 66, 72].map(x => block([x, x + 4], [-0.5, 0.6], 3.4, blackSteel)), plate([[82, -1.8], [84.4, -1.8], [82, 1.8]], 2.8, steel),
        trigger([34, 41], -4.8, 3, steel, bright), block([48, 50], [1.8, 3.2], 1.6, blackSteel), block([79, 80], [1.6, 3.4], 0.8, blackSteel),
    ),
    moving: { slide: { shape: all(rod([44, 0.4, 1.6], [44, 0.4, 3.6], 0.5, bright), block([39, 47], [-0.3, 1], [1.2, 1.9], bright)), by: [-8, 0] }, magazine: { shape: all(disc([48, -7.6], 6.6, 4.8, steel), disc([48, -7.6], 2, 5.6, blackSteel), block([46, 50], [-4, -1.8], 2.4, steel)), by: [0, -14] } },
    hold: { carry: "long", grip: [28, -4.6], support: [50, -8], sight: 3.3 },
    gun: { ...ROUNDS.tokarev, ...HEARD, speed: 490, rate: 15, magazine: 71, reload: 2.7, kg: 5.45, spread: 0.9 },
})

// pipe and pressings: its magazine out of its left side, its stock a bent rod
gun("sten", {
    called: "Sten Mk II",
    body: all(
        rod([1, 0], [24, 0], 0.8, parkerized), rod([1, 0.4], [1, -10], 0.8, parkerized), rod([1, -10], [4, -10], 0.6, parkerized), rod([24, -0.4], [14, -5.4], 0.5, parkerized),
        tube([22, 56], 0, 1.9, parkerized), block([25, 39], [-4, -1.2], 2.4, parkerized, 0.4), trigger([29, 36], -4, 3, parkerized, bright), tube([56, 65], 0, 2, parkerized), ribs([57, 64], [-1.3, 1.3], 4.4, 3, blackSteel), tube([65, 76], 0, 0.85, steel),
        block([44, 50], [-1.4, 1.4], [-4, -1], parkerized, 0.3), block([23, 24.4], [1.6, 3], 1.6, blackSteel), block([63, 64], [1.8, 3], 0.8, blackSteel),
    ),
    moving: { slide: { shape: all(rod([44, 0.6, 1.6], [44, 0.6, 4.4], 0.5, bright), block([38, 47], [-0.4, 0.9], [1.4, 2.1], bright)), by: [-8, 0] }, magazine: { shape: block([45, 48.6], [-1, 1], [-22, -3], blackSteel), by: [0, 0, -16] } },
    hold: { carry: "long", grip: [27, -4], support: [60, -1.6], sight: 2.9 },
    gun: { ...ROUNDS.para9, ...HEARD, speed: 365, rate: 9, magazine: 32, reload: 2.1, kg: 3.2, spread: 1 },
})

// its bolt wrapped round the barrel, its magazine up through the grip
gun("uzi", {
    called: "Uzi",
    body: all(
        block([20, 50], [-3, 2], 3.4, steel, 0.5), ribs([24, 46], [-2.2, 0.2], 3.9, 4, blackSteel), plate([[30, -3], [36.4, -3], [35.6, -13], [30.6, -13]], 3.2, polymer, 0.5), trigger([36.4, 42.4], -3, 3.4, steel, bright),
        block([43, 50], [-5.4, -1], 4, polymer, 0.8), tube([50, 56], 0, 0.95, steel), tube([50, 52], 0, 1.7, steel), block([21, 23], [2, 3.8], 1.6, blackSteel), block([47, 48], [2, 3.8], 0.8, blackSteel),
        rod([20, -1.6, 1], [5, -3, 1], 0.5, steel), rod([20, -1.6, -1], [5, -3, -1], 0.5, steel), plate([[2.6, -10], [3.4, 0], [5.4, 0], [4.8, -10]], 3, steel, 0.4),
    ),
    moving: { slide: { shape: all(block([36, 38], [1.8, 3.2], 1.6, blackSteel), block([31, 38], [0.4, 1.6], [1, 1.9], bright)), by: [-7, 0] }, magazine: stick(31.8, 3.2, -8, 15) },
    hold: { carry: "long", grip: [33.4, -8], support: [46.6, -4], sight: 3.7 },
    gun: { ...ROUNDS.para9, ...HEARD, speed: 400, rate: 10, magazine: 32, reload: 1.8, kg: 3.5, spread: 0.8 },
})

gun("mp5", {
    called: "MP5",
    body: all(
        plate([[0, -11.6], [0, 1], [3, 1.4], [20, 0.8], [22, -3.4], [16, -3.6], [6, -8]], 3.2, polymer, 0.8), block([20, 47], [-2.6, 1.8], 3.2, blackSteel, 0.8), block([22, 38], [-4.6, -2.4], 3, polymer, 0.4),
        plate([[25, -4.4], [30, -4.4], [27.6, -12.8], [23, -12]], 2.8, polymer, 0.7), trigger([30, 36], -4.4, 3.2, polymer, steel), block([47, 63], [-3.4, 0.4], 4, polymer, 1), ribs([49, 62], [-2.6, -0.6], 4.6, 5, blackSteel),
        tube([46, 62], 1.8, 0.9, blackSteel), tube([63, 68], 0, 0.95, blackSteel), block([61, 63], [0.4, 2.2], 1.6, blackSteel), block([61.8, 62.6], [2.2, 3.8], 0.8, blackSteel), bow([62.2, 3], 1.6, 0.4, 0, 180, blackSteel), disc([23.4, 3], 1, 2.4, blackSteel),
    ),
    moving: { slide: { shape: all(rod([54, 2, -0.8], [54, 3, -3.2], 0.5, steel), block([36, 42], [0.2, 1.4], [0.9, 1.9], bright)), by: [-6, 0] }, magazine: { shape: curved([68.6, -2.4], 25.4, 3, 180, 218, 1.8, blackSteel), by: [2, -14] } },
    hold: { carry: "long", grip: [27, -8], support: [55, -3], sight: 3.8 },
    gun: { ...ROUNDS.para9, ...HEARD, speed: 400, rate: 13.3, magazine: 30, reload: 1.9, kg: 2.9, spread: 0.4 },
})

// a bullpup: its magazine flat along the top, holes to put both hands through
gun("p90", {
    called: "P90",
    body: all(
        plate([[0, -10], [0, 1], [38, 1], [40, -2.4], [34, -11], [31, -11.6], [28.4, -6.6], [24, -6.6], [22.6, -11.6], [17.6, -11.6], [16.4, -7.4], [11, -7.4], [8, -11]], 4.4, polymer, 1),
        block([24, 44], [-1.8, 1.2], 3, blackSteel, 0.5), tube([44, 50], -0.4, 0.95, blackSteel), block([20, 36], [3.2, 4.2], 1.8, blackSteel), block([22, 24], [1, 3.6], 2, blackSteel), block([33, 35], [1, 3.6], 2, blackSteel), tube([22, 35], 5.2, 1.3, blackSteel), tube([34.6, 35.4], 5.2, 0.9, art.material({ matter: "glass", base: ["#7a2a20", "#c04a34"], rough: 0.1 })),
        trigger([25, 28], -6, 3, polymer, steel),
    ),
    moving: { slide: { shape: block([34, 36], [-0.8, 0.4], 5.4, blackSteel), by: [-5, 0] }, magazine: { shape: all(block([2, 31], [1, 2.8], 2.8, art.material({ matter: "glass", base: ["#4a4438", "#6a6250", "#8a8068"], rough: 0.3 })), block([3, 29], [1.4, 2.2], 3.4, brass)), by: [-3, 10] } },
    hold: { carry: "long", grip: [20, -9], support: [32, -9], sight: 5.2 },
    gun: { ...ROUNDS.fn57, ...HEARD, speed: 715, rate: 15, magazine: 50, reload: 2.2, kg: 3, spread: 0.45, zoom: 1.4 },
})
