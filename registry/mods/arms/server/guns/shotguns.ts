// Shotguns: nine balls a shell, all of it up close.
import { all, block, bow, disc, plate, ribs, rod, trigger, tube } from "../draw"
import { blackSteel, brass, bright, polymer, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const SHELL = { ...ROUNDS.gauge12, pellets: 9, sound: "arms:shotgun", reloadSound: "arms:shell_in" } as const
/** A wooden or moulded forend round the magazine tube, drawn back and shoved forward each shot. */
const pump = (from: number, to: number, m: ArtMaterial, line = blackSteel) => ({ shape: all(block([from, to], [-4.6, -1.6], 4.2, m, 1), ribs([from + 1.6, to - 1], [-3.8, -2.4], 4.8, 6, line)), by: [-9, 0] } as const)
const stock = (m: ArtMaterial, pad: ArtMaterial, w = 3.8) => all(plate([[0, -14], [0, -3.6], [20, -2.4], [32, -1.2], [32, -5], [28, -5.6], [20, -7.2]], w, m, 1), block([-1.2, 0.2], [-14, -3.6], w, pad))

gun("m1897", {
    called: "Winchester M1897",
    body: all(stock(walnut, steel), block([31, 52], [-4.8, 1.4], 3.2, steel, 0.6), trigger([32, 38.6], -4.8, 3, steel, bright), tube([52, 100], 0, 1.15, steel), tube([52, 90], -2.8, 1, steel), block([88, 90], [-3.8, 1.2], 2.4, steel), block([76, 88], [1, 2.2], 3, steel, 0.4), ribs([77, 88], [0.4, 1.4], 3.6, 5, blackSteel), block([98, 99], [1, 2], 0.8, brass), block([88, 96], [-2, -1], 1.6, steel)),
    moving: { pump: pump(58, 73, walnut, walnut), hammer: { shape: plate([[31.4, 0], [33, 0], [31.6, 3], [29.6, 3.6], [29.8, 2.6]], 0.8, blackSteel), about: [32.4, 0], turn: -38 }, slide: { shape: block([40, 48], [-0.6, 1], [0.6, 2], bright), by: [-7, 0] } },
    hold: { carry: "long", grip: [28, -4.4], support: [65, -3.6], sight: 2 },
    gun: { ...SHELL, speed: 400, action: "pump", rate: 1.8, magazine: 6, reload: 0.6, loads: "each", kg: 3.6, spread: 2.6 },
})

gun("remington_870", {
    called: "Remington 870",
    body: all(stock(polymer, blackSteel), block([31, 51], [-4.2, 1.6], 3.2, blackSteel, 0.8), trigger([32.4, 39], -4.2, 3.2, blackSteel, steel), tube([51, 98], 0.2, 1.15, blackSteel), tube([51, 95], -2.6, 1.05, blackSteel), block([91, 93], [-3.6, 1.2], 2.4, blackSteel), block([96, 97], [1.2, 2.2], 0.8, bright)),
    moving: { pump: pump(57, 74, polymer), slide: { shape: block([39, 47], [-0.6, 1], [0.6, 2], bright), by: [-7, 0] } },
    hold: { carry: "long", grip: [28, -4.4], support: [65, -3.6], sight: 2.1 },
    gun: { ...SHELL, speed: 400, action: "pump", rate: 1.9, magazine: 7, reload: 0.55, loads: "each", kg: 3.2, spread: 2.2 },
})

// its stock folded over the top, a hook on the end of it, a heat shield full of holes
gun("spas12", {
    called: "SPAS-12",
    body: all(
        block([20, 46], [-4.4, 1.6], 3.8, blackSteel, 0.6), plate([[23, -4.4], [28, -4.4], [25.6, -13.4], [21, -12.4]], 3, polymer, 0.8), trigger([28.4, 34.8], -4.4, 3.4, polymer, steel), tube([46, 86], 0, 1.2, blackSteel), tube([46, 82], -2.8, 1.15, blackSteel), block([46, 78], [0.4, 2], 3.2, blackSteel, 0.4), ribs([48, 77], [1.4, 2.6], 2, 9, steel), block([80, 82], [-4, 1.4], 2.8, blackSteel), block([84, 85], [1, 2.6], 0.8, bright),
        rod([20, 2, 1.4], [44, 3.4, 1.4], 0.5, steel), rod([20, 2, -1.4], [44, 3.4, -1.4], 0.5, steel), block([44, 47], [2.2, 4.6], 3.6, blackSteel, 0.3), rod([20, 0], [3, -1.6], 0.7, steel), plate([[-0.4, -11], [-0.4, 0.6], [2, 0.6], [2.2, -11]], 3.4, blackSteel, 0.4), bow([4.8, -9.6], 3, 0.6, 180, 360, steel),
    ),
    moving: { pump: pump(53, 74, polymer), slide: { shape: all(block([34, 43], [-0.8, 0.9], [0.8, 2.3], bright), rod([42, 0, 2], [42, 0, 4], 0.5, steel)), by: [-7, 0] } },
    hold: { carry: "long", grip: [25, -8.6], support: [63, -3.8], sight: 2.4 },
    gun: { ...SHELL, speed: 400, action: "semi", rate: 4, magazine: 8, reload: 0.55, loads: "each", kg: 4.4, spread: 2.8 },
})

// a drum of twenty and a shoulder that hardly feels it: five shells a second
gun("aa12", {
    called: "AA-12",
    body: all(
        plate([[0, -10.4], [0, 1.8], [60, 1.8], [60, -4], [38, -5], [22, -5], [14, -6], [3, -10.4]], 4.6, polymer, 0.9), plate([[24, -4.8], [29.4, -4.8], [27.4, -14], [22.6, -13]], 3.2, polymer, 0.8), trigger([29.6, 36.4], -4.8, 3.6, polymer, steel), tube([60, 92], 0, 1.4, blackSteel), block([14, 58], [1.8, 2.8], 1.6, blackSteel), block([16, 17.6], [2.8, 5.4], 1.6, blackSteel), block([56, 57.2], [2.8, 5.4], 0.8, blackSteel), block([54, 60], [-5.4, -3], 4.6, polymer, 0.6), tube([90, 93], 0, 1.7, blackSteel),
    ),
    moving: { slide: { shape: block([32, 41], [-0.6, 1], [1, 2.7], bright), by: [-6, 0] }, magazine: { shape: all(disc([45, -11.4], 7.4, 5, blackSteel), disc([45, -11.4], 2, 5.8, steel), block([42, 48], [-6, -3.4], 3.2, blackSteel)), by: [0, -18] } },
    hold: { carry: "long", grip: [26, -9.4], support: [57, -4.8], sight: 5.2 },
    gun: { ...SHELL, reloadSound: "arms:magazine", speed: 380, action: "auto", rate: 5, magazine: 20, reload: 2.9, kg: 5.8, spread: 3 },
})
