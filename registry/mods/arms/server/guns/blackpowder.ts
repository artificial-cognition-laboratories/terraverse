// Black powder: one shot, a long while loading, and a bank of smoke. What they fire is heavy and slow.
import { all, ball, block, bow, disc, plate, rod, taper, trigger, tube, type P } from "../draw"
import { blackSteel, brass, bright, cord, iron, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const HEARD = { sound: "arms:musket", reloadSound: "arms:ramrod", effects: { muzzle: "arms:powder_smoke" } } as const

/** A flintlock's lock on its right side, its pan at `x`: the plate, the frizzen stood over the pan. */
const lock = (x: number, y: number, z: number) => all(
    plate([[x - 8, y - 1.6], [x - 6, y + 0.4], [x + 3, y + 0.6], [x + 5, y - 1], [x + 1, y - 2]], z * 2 + 0.8, iron),
    block([x, x + 2], [y + 0.4, y + 1.1], [z - 0.8, z + 1.2], brass), plate([[x + 1.6, y + 1], [x + 2.6, y + 1], [x + 2, y + 4], [x + 1, y + 4]], z * 2, iron),
)
/** Its cock, a flint in its jaws, that falls on the frizzen. */
const cock = (x: number, y: number, z: number) => ({
    shape: all(rod([x - 4, y - 0.6, z + 0.8], [x - 5, y + 2.4, z + 0.8], 0.55, iron), rod([x - 5, y + 2.4, z + 0.8], [x - 3.6, y + 4, z + 0.8], 0.6, iron), rod([x - 3.4, y + 3.8, z + 0.8], [x - 2.4, y + 3.8, z + 0.8], 0.4, blackSteel)),
    about: [x - 4, y - 0.6, z + 0.8], turn: -38,
} as const)
/** A long gun's stock, its butt dropped `drop`, to where its wood ends. */
const stock = (to: number, drop: number, w: number, wrist = 34): readonly P[] => [[0, -drop - 11], [0, -drop], [18, -3.4], [wrist, -1.4], [wrist + 14, -0.4], [to, -0.4], [to, -2.6], [wrist + 24, -4], [wrist + 8, -5], [wrist - 4, -5.2], [22, -drop - 6.4]]

// a bronze tube on a pole, a match put to its touch hole
gun("hand_cannon", {
    called: "Hand cannon",
    body: all(rod([0, -1.6], [62, -0.8], 1.7, walnut), tube([58, 92], 0, 2.7, brass), tube([57, 61], 0, 3.4, brass), tube([74, 76], 0, 3.2, brass), tube([88, 92.6], 0, 3.4, brass), tube([92.4, 93], 0, 1.4, blackSteel), block([62, 63.6], [2.6, 3.5], 1.6, blackSteel)),
    hold: { carry: "long", grip: [22, -1.4], support: [54, -1.4], sight: 3.4 },
    gun: { ...ROUNDS.musket, ...HEARD, speed: 180, action: "single", rate: 0.5, magazine: 1, reload: 6, kg: 4.5, spread: 3 },
})

// its slow match held in a serpentine, dropped into the pan by a long lever
gun("arquebus", {
    called: "Matchlock arquebus",
    body: all(
        plate([[0, -12.4], [-0.6, -5.4], [16, -3.4], [32, -1.4], [44, -0.6], [112, -0.6], [112, -2.8], [56, -4.2], [30, -5.4], [16, -9.4]], 4.6, walnut, 1),
        taper([42, 130], 0.6, 1.7, 1.25, iron), tube([127, 130.4], 0.6, 1.6, iron), block([44, 54], [-2.6, 0], 5.8, iron), block([50, 52.4], [0.2, 1], [2, 4], brass),
        rod([34, -6.4], [46, -4.6], 0.5, iron), rod([60, -3.4], [110, -2.8], 0.45, walnut), block([128, 129], [1.8, 3.2], 0.8, iron), block([56, 57], [2.2, 3.4], 1.6, iron),
    ),
    moving: { hammer: { shape: all(rod([56, -1, 3.2], [58, 3.6, 3.2], 0.5, iron), rod([58, 3.6, 3.2], [55.6, 5.4, 3.2], 0.5, iron), rod([55.8, 5.6, 3.2], [59, 8, 3.2], 0.45, cord)), about: [56, -1, 3.2], turn: 50 } },
    hold: { carry: "long", grip: [31, -3.6], support: [66, -3], sight: 3.2 },
    gun: { ...ROUNDS.musket, ...HEARD, speed: 300, action: "single", rate: 0.5, magazine: 1, reload: 6.5, kg: 5.2, spread: 1.6 },
})

gun("flintlock_pistol", {
    called: "Flintlock pistol",
    body: all(
        plate([[0, -9.4], [-1.4, -7], [3, -2.8], [9, -1], [30, -0.6], [30, -2.8], [14, -4], [8, -5], [4.4, -9.4]], 3.4, walnut, 0.8), ball([0.6, -8.8], 2, brass),
        taper([10, 38], 0.4, 1.3, 1, iron), rod([16, -2.6], [37, -1.6], 0.4, walnut), lock(14, -0.6, 1.6), trigger([10, 16], -4, 2.6, brass, iron), tube([28, 30], 0, 1.7, brass),
    ),
    moving: { hammer: cock(14, -0.6, 1.6) },
    hold: { carry: "pistol", grip: [3.4, -6], sight: 1.6 },
    gun: { ...ROUNDS.pistolBall, ...HEARD, speed: 200, action: "single", rate: 0.8, magazine: 1, reload: 4, kg: 1.3, spread: 1.6 },
})

// a brass barrel belled at the mouth, a handful of shot in it
gun("blunderbuss", {
    called: "Blunderbuss",
    body: all(
        plate(stock(58, 4.4, 4.2, 26), 4.4, walnut, 1), taper([38, 62], 0.4, 1.9, 2, brass), taper([60, 72], 0.4, 2, 3.5, brass), tube([72, 75.4], 0.4, 4.2, brass), tube([75, 75.8], 0.4, 3, blackSteel),
        lock(38, -0.6, 2.4), trigger([30, 37], -4.8, 3, brass, iron), block([-0.8, 0.4], [-15.4, -4.4], 4.4, brass), rod([48, -3.6], [68, -2.8], 0.45, walnut),
    ),
    moving: { hammer: cock(38, -0.6, 2.4) },
    hold: { carry: "long", grip: [25, -4], support: [52, -3], sight: 4 },
    gun: { ...ROUNDS.musket, ...HEARD, grams: 4, mm: 9, speed: 260, pellets: 12, action: "single", rate: 0.6, magazine: 1, reload: 5.5, kg: 3.2, spread: 6 },
})

const musket = (long: number, wood: number) => all(
    plate(stock(wood, 5.4, 4.4), 4.4, walnut, 1), block([-0.8, 0.4], [-16.4, -5.4], 4.4, brass), taper([46, long], 0.6, 1.6, 1.1, iron),
    rod([64, -3.2], [long - 1, -1.8], 0.4, iron), lock(47, -0.4, 2.4), trigger([38, 46], -5, 3, brass, iron), disc([42, -1.2], 0.7, 5.4, brass),
)
gun("brown_bess", {
    called: "Brown Bess",
    body: all(musket(147, 136), tube([72, 74], -0.8, 2.6, brass), tube([104, 106], -0.6, 2.3, brass), tube([134, 137], -0.4, 2.1, brass), block([143, 144.4], [1.6, 2.6], 0.8, iron)),
    moving: { hammer: cock(47, -0.4, 2.4) },
    hold: { carry: "long", grip: [34, -3.4], support: [70, -2.6], sight: 2.8 },
    gun: { ...ROUNDS.musket, ...HEARD, speed: 450, action: "single", rate: 0.6, magazine: 1, reload: 6, kg: 4.8, spread: 1 },
})

// rifled, shorter, a patchbox in its butt: what it's aimed at it hits
gun("baker_rifle", {
    called: "Baker rifle",
    body: all(musket(116, 108), disc([12, -9.4], 2, 5, brass), block([8, 16], [-11, -8], 5, brass, 0.4), tube([106, 109], -0.4, 2.1, brass), block([112, 113], [1.7, 3], 0.8, brass), block([64, 65.4], [2, 3.2], 1.6, iron), bow([41, -6.4], 3, 0.5, 170, 300, brass)),
    moving: { hammer: cock(47, -0.4, 2.4) },
    hold: { carry: "long", grip: [34, -3.4], support: [68, -2.6], sight: 3.1 },
    gun: { ...ROUNDS.rifleBall, ...HEARD, speed: 380, action: "single", rate: 0.6, magazine: 1, reload: 6.5, kg: 4.1, spread: 0.3 },
})

// a cap in place of a flint, bright steel, three bands
gun("springfield_1861", {
    called: "Springfield 1861",
    body: all(
        plate(stock(130, 5, 4.2), 4.2, walnut, 1), block([-0.8, 0.4], [-16, -5], 4.2, bright), taper([46, 142], 0.6, 1.5, 1.05, bright), rod([64, -3], [141, -1.6], 0.4, bright),
        plate([[38, -2], [40, 0], [50, 0.2], [52, -1.6], [47, -2.8]], 5.4, bright), block([48, 50], [1.6, 3], [0.4, 2.4], bright), trigger([38, 46], -4.8, 3, bright, steel),
        ...[74, 100, 126].map(x => tube([x, x + 2], -0.6, 2.4, bright)), block([138, 139.4], [1.6, 2.7], 0.8, steel), block([58, 60], [2, 3.4], 1.6, steel),
    ),
    moving: { hammer: { shape: all(rod([45, -0.6, 2.8], [44, 2.6, 2.8], 0.6, bright), rod([44, 2.6, 2.8], [46.4, 4.4, 2.4], 0.65, bright), rod([44, 2.8, 2.8], [42, 3.8, 2.8], 0.4, bright)), about: [45, -0.6, 2.8], turn: -40 } },
    hold: { carry: "long", grip: [34, -3.4], support: [70, -2.6], sight: 3.2 },
    gun: { ...ROUNDS.minie, ...HEARD, speed: 300, action: "single", rate: 0.7, magazine: 1, reload: 5, kg: 4.1, spread: 0.25 },
})
