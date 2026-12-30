// Sniper rifles: a scope, a long barrel, and a round that arrives before it's heard.
import { all, ball, block, plate, ribs, rod, taper, trigger, tube } from "../draw"
import { beech, blackSteel, bright, drab, lens, polymer, steel, tan } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const HEARD = { sound: "arms:heavy_rifle", reloadSound: "arms:magazine" } as const
/** A scope on its mounts: `y` its middle, `foot` what it stands on. */
const scope = (from: number, to: number, y: number, foot: number) => all(
    tube([from + 5, to - 7], y, 1.3, blackSteel), taper([from, from + 6], y, 2, 1.7, blackSteel), taper([to - 9, to], y, 1.6, 2.6, blackSteel), tube([from - 0.8, from], y, 1.3, lens), tube([to + 1.6, to + 2.4], y, 1.7, lens),
    block([from + 7, from + 9], [foot, y], 2, steel), block([to - 12, to - 10], [foot, y], 2, steel), block([(from + to) / 2 - 2, (from + to) / 2], [y + 1, y + 2.6], 1.6, blackSteel), block([(from + to) / 2 - 2, (from + to) / 2], [y - 0.8, y + 0.8], [1, 2.8], blackSteel),
)
const bolt = (x: number) => ({ shape: all(tube([x - 7, x + 9], 0, 0.95, bright), rod([x, 0, 0.6], [x - 1, -1.8, 3.6], 0.45, bright), ball([x - 1.2, -2.4, 4.2], 0.95, blackSteel)), by: [-9, 0], about: [x + 1, 0], turn: [-70, 0, 0] } as const)
const legs = (x: number, y: number, long: number) => all(rod([x, y, 1], [x + long, y - 0.8, 1.8], 0.5, blackSteel), rod([x, y, -1], [x + long, y - 0.8, -1.8], 0.5, blackSteel))
const box = (x: number, w: number, top: number, long: number) => ({ shape: plate([[x, top], [x + w, top], [x + w + 0.4, top - long], [x + 0.4, top - long]], 2.4, blackSteel), by: [0, -long - 4] } as const)

gun("svd", {
    called: "SVD Dragunov",
    body: all(
        plate([[0, -12], [0, -0.6], [24, -1], [30, -1.6], [31, -4], [28.6, -13], [25.4, -12.4], [24.4, -8.4], [22, -5.2], [9, -5], [8, -8], [20, -9.6], [24, -11], [23, -12.4]], 3.4, beech, 0.7), block([28, 56], [-3.6, 1.8], 3, steel, 0.7), trigger([31, 37], -3.6, 3.4, steel, bright),
        block([56, 78], [-3.4, 1.6], 3.8, beech, 0.9), ribs([59, 76], [-1.2, 0.2], 4.5, 5, blackSteel), tube([78, 114], 0, 0.85, steel), tube([78, 88], 1.8, 0.7, steel), block([98, 100], [0.6, 3], 1, blackSteel), tube([114, 122], 0, 1.1, steel), scope(20, 52, 5.4, 1.6), block([5, 14], [-0.8, 1.2], 2.6, beech, 0.5),
    ),
    moving: { slide: { shape: all(block([40, 48], [-0.4, 1], [0.8, 1.9], bright), rod([47, 0.4, 1.6], [47, 0.4, 3.6], 0.45, bright)), by: [-8, 0] }, magazine: box(42, 7.4, -3, 7.4) },
    hold: { carry: "long", grip: [28, -8.4], support: [66, -3.6], sight: 5.4 },
    gun: { ...ROUNDS.russian54, ...HEARD, speed: 830, action: "semi", rate: 3.5, magazine: 10, reload: 2.2, kg: 4.3, spread: 0.06, zoom: 4 },
})

gun("m24", {
    called: "M24",
    body: all(
        plate([[0, -12], [0, -1], [8, -0.8], [24, -2], [32, -3], [32, -6.4], [28, -7.4], [23, -5.8], [12, -7]], 4, polymer, 1), block([30, 82], [-4.8, -0.6], 4.2, polymer, 1.2), block([32, 54], [-1.6, 1.4], 3, blackSteel, 0.8), taper([54, 109], 0, 1.4, 1.1, blackSteel), trigger([35, 41.4], -4.8, 3, blackSteel, steel), block([42, 50], [-5.4, -4.6], 2.4, blackSteel), scope(28, 62, 5, 1.2), legs(80, -4, 20),
    ),
    moving: { bolt: bolt(39) },
    hold: { carry: "long", grip: [29, -5.6], support: [62, -4.4], sight: 5 },
    gun: { ...ROUNDS.nato762, ...HEARD, reloadSound: "arms:bolt", speed: 790, action: "bolt", rate: 0.9, magazine: 5, reload: 2.8, kg: 5.5, spread: 0.02, zoom: 6 },
})

// a hole through its stock for the thumb, .338 out to a mile
gun("awm", {
    called: "AWM",
    body: all(
        plate([[0, -12.4], [0, 0.6], [16, 0.6], [20, -1.4], [30, -1.4], [30, -12.4], [26, -12.4], [24.4, -8], [20, -5], [17, -5.4], [15, -9.4], [5, -9.8]], 4.2, drab, 1), block([28, 78], [-4.6, -0.6], 4.4, drab, 1), block([30, 54], [-1.6, 1.6], 3.2, blackSteel, 0.7), taper([54, 112], 0, 1.5, 1.25, blackSteel), tube([111, 120], 0, 1.9, blackSteel), ribs([112.6, 119], [-1, 1], 4.6, 3, steel), trigger([31, 37.4], -4.6, 3.2, drab, steel), scope(26, 63, 5.6, 1.4), legs(76, -4, 22), block([6, 15], [0.4, 1.8], 2.8, drab, 0.6),
    ),
    moving: { bolt: bolt(37), magazine: box(42, 9, -4, 5.6) },
    hold: { carry: "long", grip: [27.6, -8.6], support: [62, -4.4], sight: 5.6 },
    gun: { ...ROUNDS.lapua, ...HEARD, sound: "arms:sniper", speed: 936, action: "bolt", rate: 0.75, magazine: 5, reload: 2.8, kg: 6.9, spread: 0.02, zoom: 8 },
})

// half-inch bullets, an arrowhead brake, its whole barrel driven back into it
gun("m82", {
    called: "Barrett M82",
    body: all(
        plate([[0, -8], [0, 1.6], [12, 2.4], [58, 2.4], [58, -3], [46, -4.4], [20, -4.4], [12, -3], [3, -8]], 4, tan, 0.6), ribs([22, 54], [2.4, 3.2], 2, 11, blackSteel), plate([[26, -4], [31, -4], [28.8, -13], [24.2, -12]], 3, polymer, 0.8), trigger([31.4, 38], -4.2, 3.6, blackSteel, steel), block([-1.6, 0.4], [-8.4, 1.8], 4, polymer, 0.4), scope(24, 58, 7, 3), rod([48, 3.2, 1.4], [58, 6, 2.4], 0.5, blackSteel), rod([60, -3, 1], [82, -4.4, 2], 0.6, blackSteel), rod([60, -3, -1], [82, -4.4, -2], 0.6, blackSteel),
    ),
    moving: { barrel: { shape: all(taper([56, 126], 0, 1.7, 1.4, blackSteel), plate([[126, -1.6], [129, -3.8], [130, -1.6], [133, -3.8], [134, 0], [133, 3.8], [130, 1.6], [129, 3.8], [126, 1.6]], 3.2, blackSteel)), by: [-3, 0] }, slide: { shape: all(block([38, 48], [-0.6, 1.4], [1, 2.4], bright), rod([46, 0, 2], [46, 0, 4.4], 0.6, steel)), by: [-9, 0] }, magazine: box(41, 9.6, -3.6, 12) },
    hold: { carry: "long", grip: [28, -8.4], support: [54, -5], sight: 7 },
    gun: { ...ROUNDS.bmg50, ...HEARD, sound: "arms:sniper", speed: 853, action: "semi", rate: 1.8, magazine: 10, reload: 3.2, kg: 14, spread: 0.05, zoom: 8 },
})
