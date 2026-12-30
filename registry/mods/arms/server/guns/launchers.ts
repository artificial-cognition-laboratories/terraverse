// What throws a bang, and what throws fire.
import { all, block, plate, rod, taper, trigger, tube } from "../draw"
import { beech, blackSteel, bright, olive, steel, straw, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const splinter = { grams: 0.5, speed: 1200, mm: 5 } as const
const ROCKET = { sound: "arms:rocket", reloadSound: "arms:shell_in", action: "single", magazine: 1, recoilless: true } as const
const FLIGHT = { muzzle: "arms:backblast", tracer: "arms:rocket_trail" } as const

// a stovepipe on the shoulder, loaded from behind
gun("bazooka", {
    called: "M1 Bazooka",
    body: all(
        tube([0, 137], 0, 3.4, olive), tube([-0.6, 0.6], 0, 2.6, blackSteel), tube([136.4, 137.6], 0, 2.6, blackSteel), tube([0, 2], 0, 4, olive), tube([66, 68], 0, 3.9, olive), plate([[52, -3], [57, -3], [55, -13], [50.6, -12.4]], 2.8, walnut, 0.8), trigger([57, 64], -3.4, 3.4, steel, bright), block([72, 76], [-12.6, -3], 2.6, walnut, 0.8), plate([[26, -3], [44, -3], [40, -9], [28, -11]], 3, walnut, 0.8), block([50, 62], [-4.6, -3], 2.8, steel),
        block([128, 129.6], [0, 7], [-4.6, -3.4], blackSteel), block([64, 65.6], [0, 7], [-4.6, -3.4], blackSteel), ...[-1, 1].map(z => rod([137, 0, z], [138, 0, z], 0.4, steel)),
    ),
    hold: { carry: "long", grip: [53, -8.6], support: [74, -9], sight: 6 },
    gun: { ...ROUNDS.rocket, ...ROCKET, speed: 81, rate: 1, reload: 3.4, kg: 5.8, spread: 0.7, bursts: { joules: 9.5e5, fragments: 60, fragment: splinter, sound: "arms:blast" }, effects: FLIGHT },
})

// its rocket sits in the front of it, and is gone once it's fired
gun("rpg7", {
    called: "RPG-7",
    body: all(
        tube([12, 92], 0, 2.2, steel), taper([2, 14], 0, 4.2, 2.3, steel), tube([0, 3], 0, 4.6, steel), tube([-0.4, 0.4], 0, 3.4, blackSteel), block([34, 58], [-2.8, 2.8], 5.6, beech, 1.2), plate([[60, -2], [64.6, -2], [62.4, -11.4], [58, -10.6]], 2.8, beech, 0.8), trigger([64.8, 71], -2, 3.6, steel, bright), plate([[42, -2.4], [46.4, -2.4], [45.4, -12], [41, -11.6]], 2.8, beech, 0.8),
        block([62, 63], [2, 6.4], 1.6, blackSteel), block([86, 87], [2, 6.4], 0.8, blackSteel), tube([90, 93], 0, 2.6, steel), block([60, 74], [2.4, 5.6], [-4.6, -2.4], blackSteel, 0.4),
    ),
    moving: { round: { shape: all(tube([90, 97], 0, 1.7, straw), taper([97, 107], 0, 1.9, 4.2, olive), taper([107, 122], 0, 4.2, 1.1, olive), tube([106, 108], 0, 4.4, steel), rod([122, 0], [126, 0], 0.8, bright)) } },
    hold: { carry: "long", grip: [62, -7.4], support: [44, -8], sight: 6 },
    gun: { ...ROUNDS.pg7, ...ROCKET, speed: 115, rate: 1, reload: 3, kg: 7, spread: 0.6, bursts: { joules: 3e6, fragments: 120, fragment: splinter, sound: "arms:blast" }, effects: FLIGHT },
})

// broken open like a shotgun, one fat shell at a time
gun("m79", {
    called: "M79",
    body: all(plate([[0, -13.6], [0, -3], [18, -2.4], [30, -1.6], [32, -5.4], [27, -6.2], [18, -7.6]], 4.2, walnut, 1), block([-1.2, 0.2], [-13.6, -3], 4.2, blackSteel), block([30, 40], [-5, 2], 4, steel, 0.6), trigger([32, 38.6], -5, 3.2, steel, bright)),
    moving: { barrel: { shape: all(tube([40, 73], 0, 2.9, steel), tube([72.6, 73.4], 0, 2.1, blackSteel), block([42, 60], [-4.6, -1], 4.8, walnut, 1), block([54, 57], [2.6, 7], 2, blackSteel), block([54.6, 56], [6, 8], 2.8, steel), block([70.6, 71.6], [2.6, 4.4], 0.8, blackSteel)), about: [41, -3.6], turn: -40 } },
    hold: { carry: "long", grip: [27, -4.6], support: [51, -4], sight: 6.4 },
    gun: { ...ROUNDS.grenade40, speed: 76, action: "single", rate: 2, magazine: 1, reload: 2, kg: 2.7, spread: 0.5, sound: "arms:launcher", reloadSound: "arms:shell_in", bursts: { joules: 2.3e5, fragments: 200, fragment: splinter, sound: "arms:blast" }, effects: { muzzle: "arms:backblast", tracer: "arms:tracer" } },
})

// two tanks of thickened petrol and a wand: what it touches goes on burning
gun("m2_flamethrower", {
    called: "M2 flamethrower",
    body: all(
        tube([20, 78], 0, 1.1, olive), tube([74, 86], 0, 1.7, blackSteel), tube([85, 88], 0, 2.2, steel), rod([72, -1.8], [82, -1.8], 0.5, steel), plate([[24, -1], [28.6, -1], [27.4, -11], [23, -10.6]], 2.8, blackSteel, 0.7), trigger([28.6, 35], -1, 3.8, steel, bright), plate([[62, -1], [66, -1], [65, -10.4], [61, -10]], 2.8, blackSteel, 0.7), block([20, 26], [-2, 2], 3, olive, 0.6),
        rod([20, 0], [12, -4], 0.9, blackSteel), rod([12, -4], [10, -11], 0.9, blackSteel),
        rod([-2, -14, 3.4], [-2, 6, 3.4], 3, olive), rod([-2, -14, -3.4], [-2, 6, -3.4], 3, olive), rod([4, -8, 0], [4, 3, 0], 1.8, steel), block([-4, 10], [-13, -10.6], 4, blackSteel, 0.3),
    ),
    hold: { carry: "long", grip: [25.8, -6.4], support: [63.6, -6], sight: 3 },
    gun: { ...ROUNDS.fuel, speed: 26, action: "auto", rate: 12, magazine: 120, reload: 4.5, kg: 19, spread: 2.4, recoilless: true, sound: "arms:flamethrower", reloadSound: "arms:belt", bursts: { fire: 0.9, effect: "arms:fire_splash" }, effects: { muzzle: "arms:flame_jet", tracer: "arms:flame_jet" } },
})
