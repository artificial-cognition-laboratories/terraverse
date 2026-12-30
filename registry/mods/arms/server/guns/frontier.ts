// The frontier: cartridges, levers, and the first gun that kept firing.
import { all, block, bow, disc, plate, rod, taper, trigger, tube } from "../draw"
import { blackSteel, brass, bright, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

// a loop under the hand thrown down and forward for each round, a tube of fifteen under the barrel
gun("winchester_1873", {
    called: "Winchester 1873",
    body: all(
        plate([[0, -13], [-0.4, -3.4], [18, -2.4], [32, -1.6], [32, -5.6], [28, -5.4], [20, -7]], 3.6, walnut, 0.9), block([-1, 0.2], [-13, -3.4], 3.6, brass),
        block([31, 51], [-5.4, 1.6], 3, brass, 0.4), block([38, 47], [1.6, 2.2], 2, steel), block([42, 46], [-3.6, -1.4], [0.6, 1.9], bright),
        block([51, 110], [-0.9, 0.9], 1.6, steel, 0.2), tube([51, 108], -2.4, 0.95, steel), block([51, 74], [-3.6, 0], 3.6, walnut, 0.8), block([74, 75.6], [-3.8, 1], 3.4, steel), block([104, 106], [-3.4, 1], 2, steel),
        block([107.6, 109], [0.9, 2.4], 0.8, steel), block([56, 58], [0.9, 2.2], 1.6, steel), block([39.6, 40.4], [-7, -5], 0.8, bright),
    ),
    moving: {
        lever: { shape: all(block([28.8, 44], [-6.6, -5.6], 1.6, steel), block([28.8, 29.8], [-10, -6], 1.6, steel), block([29, 37], [-10.4, -9.6], 1.6, steel), block([36.6, 37.4], [-10, -6], 1.6, steel), block([42.6, 43.4], [-8.4, -6], 1.6, steel), block([37, 43], [-8.8, -8], 1.6, steel)), about: [43.6, -5.6], turn: 62 },
        slide: { shape: all(block([31, 40], [0.4, 1.4], 1.6, bright)), by: [-7, 0] },
        hammer: { shape: plate([[33, -0.4], [34.6, -0.4], [33.4, 2.6], [31.4, 3.4], [31.4, 2.4]], 0.8, blackSteel), about: [34, -0.4], turn: -40 },
    },
    hold: { carry: "long", grip: [28, -4.6], support: [64, -2.4], sight: 2.4 },
    gun: { ...ROUNDS.wcf44, speed: 380, action: "lever", rate: 1.7, magazine: 15, reload: 0.55, loads: "each", kg: 4.3, spread: 0.35, sound: "arms:rifle", reloadSound: "arms:shell_in", effects: { muzzle: "arms:powder_smoke" } },
})

// a buffalo gun: one huge slow bullet, its breech dropped by the lever
gun("sharps_1874", {
    called: "Sharps 1874",
    body: all(
        plate([[0, -14], [-0.4, -4], [18, -2.6], [33, -1.4], [33, -5.6], [28, -5.8], [20, -7.8]], 4, walnut, 0.9), block([-1, 0.2], [-14, -4], 4, steel),
        block([32, 44], [-5.6, 1.8], 3.6, steel, 0.5), block([44, 122], [-1.3, 1.3], 2.6, steel, 0.4), block([44, 72], [-3.8, 0], 4, walnut, 0.9), rod([72, -1.6], [74, -1.6], 1.6, blackSteel),
        block([120, 121.4], [1.3, 2.7], 0.8, steel), block([54, 55.4], [1.3, 3], 1.6, steel), rod([27, -2], [27, 4], 0.4, steel), disc([27, 4.4], 1, 0.8, steel), block([33.6, 34.4], [-7, -5.4], 0.8, bright),
    ),
    moving: {
        lever: { shape: all(block([28, 44], [-6.8, -5.8], 1.6, steel), bow([32.4, -6.4], 3.4, 0.6, 180, 360, steel)), about: [43, -5.8], turn: 65 },
        hammer: { shape: all(rod([36, -1, 2.4], [35, 2.4, 2.4], 0.6, steel), rod([35, 2.4, 2.4], [37.6, 3.6, 2.2], 0.6, steel), rod([35, 2.6, 2.4], [32.8, 3.4, 2.4], 0.4, steel)), about: [36, -1, 2.4], turn: -36 },
    },
    hold: { carry: "long", grip: [28, -4.6], support: [62, -2.4], sight: 3 },
    gun: { ...ROUNDS.gov4570, speed: 415, action: "lever", rate: 0.9, magazine: 1, reload: 1.4, kg: 5.4, spread: 0.1, zoom: 1.6, sound: "arms:heavy_rifle", reloadSound: "arms:shell_in", effects: { muzzle: "arms:powder_smoke" } },
})

// two barrels side by side, short, broken open over the arm
gun("coach_gun", {
    called: "Coach gun",
    body: all(
        plate([[0, -14], [-0.4, -4], [18, -2.8], [32, -1.4], [33, -5.4], [28, -5.6], [20, -7.4]], 3.8, walnut, 0.9), block([-1, 0.2], [-14, -4], 3.8, blackSteel),
        block([32, 40], [-4.6, 1], 4.6, bright, 0.5), trigger([33, 40], -4.4, 3, steel, bright), block([37.6, 38.4], [-6.6, -4.4], 0.8, bright),
        ...[1.4, -1.4].map(z => all(rod([33.4, 0.6, z], [32.6, 2.4, z], 0.5, steel), rod([32.6, 2.4, z], [31.2, 2.8, z], 0.4, steel))),
    ),
    moving: { barrel: { shape: all(tube([40, 90], 0, 1.4, steel, 1.5), tube([40, 90], 0, 1.4, steel, -1.5), block([42, 89], [0.8, 1.6], 0.8, steel), block([43, 64], [-3.6, -0.4], 4.8, walnut, 0.9), block([88, 89], [1.6, 2.4], 0.8, brass)), about: [40.6, -3.6], turn: -38 } },
    hold: { carry: "long", grip: [28, -4.4], support: [54, -2.4], sight: 2.2 },
    gun: { ...ROUNDS.gauge12, speed: 380, pellets: 9, action: "single", rate: 3.5, magazine: 2, reload: 2.3, kg: 3, spread: 4, sound: "arms:shotgun", reloadSound: "arms:shell_in" },
})

// ten barrels turned by a crank, a stick of rounds stood in the top
const tenth = Array.from({ length: 10 }, (_, i) => i * 36 * Math.PI / 180)
gun("gatling", {
    called: "Gatling gun",
    body: all(
        tube([12, 40], 0, 5, brass), tube([10, 13], 0, 5.6, brass), tube([38, 41], 0, 5.8, brass), tube([4, 10], 0, 3, brass), block([18, 34], [-9, -5], 3, steel, 0.4),
        rod([0, -7], [18, -7], 1.3, walnut), rod([0, -13], [0, -1], 1.6, walnut), block([92, 95], [-6.4, 6.4], 1.6, steel), block([40, 94], [-6.6, -5.6], 1.6, steel), block([40, 94], [5.6, 6.6], 1.6, steel),
        rod([60, -8], [60, -14], 1.4, walnut), block([58, 62], [-8.4, -6], 2.2, steel), rod([16, 0, 5], [16, 0, 8], 0.7, steel), rod([16, 0, 8], [16, -6, 8], 0.7, steel), rod([16, -6, 8], [16, -6, 11], 0.9, walnut),
    ),
    moving: {
        spinner: { shape: all(...tenth.map(a => tube([40, 96], Math.sin(a) * 3.9, 0.95, steel, Math.cos(a) * 3.9)), tube([40, 96], 0, 1.3, steel), tube([66, 67.6], 0, 5, brass), tube([88, 89.6], 0, 5, brass)), about: [68, 0], turn: [36, 0, 0] },
        magazine: { shape: all(block([22, 27], [5, 28], 2.4, brass, 0.3), block([23, 26], [7, 27], 3.2, bright)), by: [0, 24] },
    },
    hold: { carry: "long", grip: [2, -8], support: [60, -11], sight: 8 },
    gun: { ...ROUNDS.gov4570, speed: 410, action: "auto", rate: 7, magazine: 40, reload: 3.6, kg: 38, spread: 0.7, spin: 0.5, sound: "arms:heavy_rifle", reloadSound: "arms:belt", effects: { muzzle: "arms:powder_smoke" } },
})
