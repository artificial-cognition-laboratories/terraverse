// Self-loading pistols. Each its own weight, bullet and barrel: what they're like to fire follows.
import { all, ball, block, disc, plate, ribs, rod, taper, trigger, tube } from "../draw"
import { blackSteel, bright, polymer, stainless, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const HEARD = { sound: "arms:pistol", reloadSound: "arms:magazine" } as const
const slab = (from: number, to: number, top: number, bottom: number, m: ArtMaterial, w = 2.6) => block([from, to], [bottom, top], w, m, 0.35)
/** A rear notch and a front blade on a slide's top. */
const sights = (rear: number, front: number, y: number, m = blackSteel) => all(block([rear, rear + 1], [y, y + 0.8], 1.6, m), block([front, front + 0.8], [y, y + 0.8], 0.8, m))
/** A magazine in its grip, and its floor plate. */
const magazine = (top: readonly [number, number], foot: readonly [number, number], y: Readonly<[number, number]>, plateW = 3) => all(
    plate([[top[0] + 0.4, y[0]], [top[1] - 0.4, y[0]], [foot[1] - 0.4, y[1]], [foot[0] + 0.4, y[1]]], 1.5, blackSteel),
    block([foot[0], foot[1] + 0.2], [y[1] - 0.9, y[1]], plateW, blackSteel),
)
const fallen = { turn: -40 } as const

gun("m1911", {
    called: "M1911",
    body: all(
        slab(1.8, 18, -1.1, -2.7, steel, 2.6), tube([18, 20.6], -1.9, 0.6, steel),
        plate([[0, -1.2], [2.4, -1.2], [2.4, -2.6], [1, -2.2]], 1.6, steel),
        plate([[1.6, -2.4], [7.6, -2.4], [6, -11.2], [0.3, -10.4]], 2.2, steel, 0.3),
        plate([[2.2, -3.4], [6.6, -3.4], [5.1, -10.4], [0.9, -9.8]], 3.2, walnut, 0.4),
        ball([5.4, -4.2, 1.6], 0.3, bright), ball([3, -9.2, 1.6], 0.3, bright),
        trigger([7, 12.2], -2.6, 3.1, steel, bright),
    ),
    moving: {
        slide: { shape: all(slab(2.2, 20.8, 1.3, -1.1, steel), ribs([2.8, 6.4], [-0.9, 0.9], 3.1, 3, blackSteel), block([10.2, 13.6], [0, 1.3], [0.2, 1.6], bright), tube([20.8, 21.6], 0, 0.85, blackSteel), sights(3, 19, 1.3)), by: [-4.6, 0] },
        hammer: { shape: plate([[1, -1.2], [2.3, -1.2], [1.4, 1.1], [0, 1.3], [0.2, 0.5]], 0.8, blackSteel), about: [1.8, -1.4], ...fallen },
        magazine: { shape: magazine([1.8, 6.4], [0.4, 5.6], [-4, -10.8]), by: [-1.6, -11] },
    },
    hold: { carry: "pistol", grip: [4, -6.5], support: [3.6, -8.5], sight: 2.1 },
    gun: { ...ROUNDS.acp45, ...HEARD, speed: 253, action: "semi", rate: 6, magazine: 7, reload: 1.7, kg: 1.1, spread: 0.6 },
})

// its barrel bare, its toggle joint standing up as it cycles, its grip raked far back
gun("luger", {
    called: "Luger P08",
    body: all(
        block([3, 12], [-2.6, -0.7], 2.6, steel, 0.3), taper([12, 21.6], 0, 0.95, 0.7, steel), block([20.4, 21.4], [0.6, 1.8], 0.8, steel),
        block([4, 12], [-0.7, 0.7], 2.4, steel, 0.3),
        plate([[2, -1], [8, -2.4], [4.2, -11.2], [-0.8, -10.2], [0.4, -4.4]], 2.2, steel, 0.4),
        plate([[2.6, -2.8], [6.9, -3], [3.5, -10.2], [-0.1, -9.4], [1.2, -4.6]], 3.2, walnut, 0.4),
        trigger([7.4, 12], -2.4, 2.9, steel, bright), block([8, 11], [-1.9, -1.1], 3.2, blackSteel),
    ),
    moving: {
        slide: { shape: all(block([1.6, 9.6], [0.5, 1.5], 1.6, bright), disc([4.6, 1], 1.25, 3.4, steel), block([1.4, 2.4], [1.4, 2.2], 1.6, steel)), by: [-3.6, 2.2] },
        magazine: { shape: magazine([1.2, 5.2], [-0.9, 3.6], [-4, -10.6]), by: [-4.4, -10.4] },
    },
    hold: { carry: "pistol", grip: [3.6, -6.2], support: [2.6, -8.4], sight: 1.9 },
    gun: { ...ROUNDS.para9, ...HEARD, speed: 350, action: "semi", rate: 6.5, magazine: 8, reload: 1.7, kg: 0.87, spread: 0.45 },
})

// its slide cut away over the barrel
gun("m9", {
    called: "M9",
    body: all(
        slab(1.4, 19, -1, -2.8, blackSteel, 2.8), plate([[0, -1], [2, -1], [2.4, -3], [0.8, -2.4]], 1.8, blackSteel),
        plate([[1.4, -2.4], [8, -2.4], [6.2, -11.4], [0.2, -10.6]], 3.2, blackSteel, 0.5), plate([[2, -3.4], [6.6, -3.4], [5.2, -10.4], [1, -9.8]], 4, polymer, 0.6),
        trigger([7.4, 13], -2.7, 3.2, blackSteel, steel),
        taper([9, 21.7], 0, 0.85, 0.8, bright), rod([4, -1.9, 1.7], [5.4, -1.7, 1.7], 0.3, steel),
    ),
    moving: {
        slide: { shape: all(slab(1.8, 9, 1.4, -1, steel, 2.8), slab(17.4, 20.4, 1.4, -1, steel, 2.8), block([9, 17.4], [-1, 0], 2.8, steel, 0.2), ribs([2.2, 5.6], [-0.8, 1], 3.3, 3, blackSteel), sights(2.4, 18.8, 1.4)), by: [-4.6, 0] },
        hammer: { shape: plate([[0.8, -1.2], [2, -1.2], [1.2, 1.2], [-0.2, 1.2]], 0.8, blackSteel), about: [1.4, -1.4], ...fallen },
        magazine: { shape: magazine([2, 6.8], [0.2, 5.8], [-4, -10.9], 3.4), by: [-1.8, -11] },
    },
    hold: { carry: "pistol", grip: [4.2, -6.6], support: [3.8, -8.6], sight: 2.2 },
    gun: { ...ROUNDS.para9, ...HEARD, speed: 381, action: "semi", rate: 6.5, magazine: 15, reload: 1.6, kg: 0.95, spread: 0.5 },
})

// square, no hammer, its frame moulded
gun("glock17", {
    called: "Glock 17",
    body: all(
        slab(1, 18, -1.2, -2.8, polymer, 2.8), plate([[0, -1.2], [3, -1.2], [3, -3], [1.2, -2.6]], 2.2, polymer),
        plate([[1.2, -2.6], [7.4, -2.6], [5.4, -11], [0, -10.4], [1.2, -6]], 3.2, polymer, 0.5),
        ribs([1.6, 4.6], [-9.6, -5], 3.6, 2, blackSteel),
        trigger([7.2, 13], -2.8, 3.1, polymer, blackSteel),
        block([14.4, 17.4], [-3.2, -2.8], 2, polymer),
    ),
    moving: {
        slide: { shape: all(block([0.8, 18.6], [-1.2, 1.4], 2.8, blackSteel, 0.2), ribs([1.4, 5], [-1, 1], 3.3, 3, steel), block([9.2, 12.2], [0, 1.4], [0.2, 1.6], steel), tube([18.4, 18.9], 0, 0.7, steel), sights(1.4, 17.2, 1.4, bright)), by: [-4.6, 0] },
        magazine: { shape: magazine([1.8, 6.4], [0.2, 5.2], [-4, -10.4], 3.4), by: [-2, -10.5] },
    },
    hold: { carry: "pistol", grip: [3.8, -6.4], support: [3.4, -8.4], sight: 2.2 },
    gun: { ...ROUNDS.para9, ...HEARD, speed: 375, action: "semi", rate: 7, magazine: 17, reload: 1.5, kg: 0.7, spread: 0.5 },
})

// its barrel a flat-topped wedge as long as the slide, worked by gas
gun("desert_eagle", {
    called: "Desert Eagle",
    body: all(
        slab(1.6, 21, -1.4, -3.4, stainless, 3.4), plate([[-0.6, -1.2], [2.4, -1.2], [2.6, -3.4], [0.6, -2.8]], 2, stainless),
        plate([[13, -1.4], [27, -1.4], [27, 1.2], [25.6, 2.2], [13, 2.2]], 3.2, stainless, 0.4), ribs([14, 25], [2.2, 2.6], 1.6, 6, blackSteel), tube([26.8, 27.4], 0.2, 0.85, blackSteel),
        plate([[1.4, -3], [8.6, -3], [7, -12.8], [0.4, -12]], 3.2, polymer, 0.4), plate([[2.2, -4], [7, -4], [5.7, -11.8], [1.2, -11.2]], 4.2, polymer, 0.6),
        trigger([8, 14.4], -3.2, 3.6, stainless, blackSteel),
        block([25.2, 26], [2.2, 3.3], 0.8, blackSteel),
    ),
    moving: {
        slide: { shape: all(block([1.6, 13], [-1.4, 2.2], 3.4, stainless, 0.4), ribs([2.2, 5.6], [-1.1, 1.7], 4, 3, blackSteel), block([8.6, 12.4], [0.2, 2.2], [0.4, 1.7], blackSteel), block([2, 3], [2.2, 3.3], 1.8, blackSteel)), by: [-5, 0] },
        hammer: { shape: plate([[0.6, -1.4], [2, -1.4], [1, 1.5], [-0.6, 1.5]], 0.8, blackSteel), about: [1.4, -1.6], ...fallen },
        magazine: { shape: magazine([2.2, 7.4], [0.4, 6.6], [-5, -12.4], 3.4), by: [-1.8, -12.4] },
    },
    hold: { carry: "pistol", grip: [4.6, -7.6], support: [4.2, -9.8], sight: 3.3 },
    gun: { ...ROUNDS.ae50, ...HEARD, sound: "arms:magnum", speed: 470, action: "semi", rate: 4, magazine: 7, reload: 1.9, kg: 2, spread: 0.45 },
})
