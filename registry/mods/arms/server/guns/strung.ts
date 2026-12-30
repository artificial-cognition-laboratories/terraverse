// Bows, slings and what's thrown by hand. Drawn while the button's held, loosed as it's let go: as hard as it was drawn.
import { all, ball, block, bow as bent, disc, plate, rod, tube, type P } from "../draw"
import { blackSteel, bright, cord, feather, horn, iron, leather, steel, straw, walnut, yew } from "../looks"
import { gun, thrown } from "../make"
import { ROUNDS } from "../rounds"

const SEEN = { effects: { muzzle: "arms:unseen", tracer: "arms:arrow_flight", impact: "arms:thud" }, sticks: true, sound: "arms:bow" } as const
/** An arrow on the string at `x`, pointing ahead. */
const nocked = (x: number, long: number, head: ArtMaterial = iron) => all(
    rod([x, 0], [x + long, 0], 0.45, straw), plate([[x + long, -1.2], [x + long + 4, 0], [x + long, 1.2]], 0.8, head), block([x + 2, x + 10], [-1.4, 1.4], 0.8, feather),
)
/** A string stood from tip to tip, and the arrow that goes back with it, `pull` cm. */
const strung = (x: number, tip: number, pull: number, long: number, head?: ArtMaterial): Pick<Parameters<typeof gun>[1], "moving"> => ({
    moving: { string: { shape: block([x, x + 0.8], [-tip, tip], 0.8, cord), by: [-pull, 0] }, round: { shape: nocked(x, long, head), by: [-pull, 0] } },
})
/** A bow's limb, bent through `points` up from its grip, and the same again below it. */
const limbs = (points: readonly P[], r: number, m: ArtMaterial) => all(...points.slice(1).flatMap((p, i) => {
    const from = points[i]!, thin = r * (1 - 0.5 * i / points.length)
    return [rod(from, p, thin, m), rod([from[0], -from[1]], [p[0], -p[1]], thin, m)]
}))

gun("bow", {
    called: "Bow",
    body: all(limbs([[16, 0], [15.4, 22], [11, 42], [2.4, 62]], 1.6, straw), block([14, 18], [-6, 6], 3.4, leather, 0.8), ...[1, -1].map(s => rod([2.2, 61 * s], [1.2, 65 * s], 0.7, horn))),
    ...strung(2, 62, 42, 60, iron),
    hold: { carry: "long", grip: [2.4, 0], support: [16, -3], sight: 1.5 },
    gun: { ...ROUNDS.arrow, ...SEEN, speed: 46, action: "draw", draw: 0.9, rate: 1.1, kg: 0.8, spread: 0.9, zoom: 1.2 },
})

// horn on its belly and sinew on its back, its tips curled forward: short, and as strong as one twice its length
gun("recurve_bow", {
    called: "Composite recurve bow",
    body: all(limbs([[17, 0], [17.6, 12], [13, 28], [4, 42], [2.4, 48], [6, 55]], 1.8, horn), limbs([[18.4, 1], [19, 12], [14.4, 28.6], [5.4, 42.8]], 0.7, yew), block([15, 19.6], [-6, 6], 3.4, leather, 0.8), ...[14, -14].map(y => block([15, 19], [y - 0.8, y + 0.8], 3, cord))),
    ...strung(2.4, 49, 46, 60, bright),
    hold: { carry: "long", grip: [2.8, 0], support: [17, -3], sight: 1.5 },
    gun: { ...ROUNDS.arrow, ...SEEN, speed: 58, action: "draw", draw: 0.8, rate: 1.3, kg: 0.9, spread: 0.7, zoom: 1.2 },
})

// as tall as whoever draws it: yew, sap outside and heart inside
gun("longbow", {
    called: "English longbow",
    body: all(limbs([[17, 0], [16.4, 24], [13.4, 48], [8, 70], [2, 88]], 1.9, yew), limbs([[18.4, 1], [17.8, 24], [14.8, 48], [9.2, 70]], 0.8, straw), block([15, 19.4], [-5, 5], 3.4, leather, 0.8), ...[1, -1].map(s => rod([2, 87 * s], [0.8, 91 * s], 0.8, horn))),
    ...strung(1.8, 88, 54, 70, steel),
    hold: { carry: "long", grip: [2.2, 0], support: [17, -2.6], sight: 1.5 },
    gun: { ...ROUNDS.arrow, ...SEEN, grams: 60, speed: 55, action: "draw", draw: 1.4, rate: 0.75, kg: 1, spread: 0.5, zoom: 1.3 },
})

// wheels at its tips let it go heavy to draw and light to hold
gun("compound_bow", {
    called: "Compound bow",
    body: all(
        plate([[14, -26], [17, -26], [20, -10], [17.6, -3], [17.6, 4], [20.4, 11], [17, 26], [14, 26], [16, 12], [14.6, 4], [14.6, -4], [16, -10]], 3, blackSteel, 0.4), block([13.6, 17.4], [-8, 0], 3.4, leather, 0.8), limbs([[15.4, 24], [10, 34], [4.6, 40]], 1.2, blackSteel),
        ...[41, -41].map(y => all(disc([4.2, y], 3.8, 1.6, steel), disc([4.2, y], 1.4, 2.4, bright))), block([6.4, 7.2], [-39, 39], [-1.6, -0.8], cord), rod([15.6, 8, -1.4], [8, 8, -1.4], 0.4, steel), tube([18, 30], -6, 0.9, blackSteel), tube([28, 33], -6, 1.4, blackSteel), block([18, 20], [2.4, 7], [0.8, 2.4], steel),
    ),
    ...strung(1.6, 40, 44, 58, bright),
    hold: { carry: "long", grip: [2, 0], support: [15.6, -4], sight: 4.5 },
    gun: { ...ROUNDS.arrow, ...SEEN, speed: 92, action: "draw", draw: 0.7, rate: 1.4, kg: 1.9, spread: 0.2, zoom: 1.6 },
})

// steel across a stock, spanned with a lever: slow, and nothing worn by hand stops it
gun("crossbow", {
    called: "Crossbow",
    body: all(
        plate([[0, -8], [0, -1], [16, -1.6], [60, -1], [60, -4.6], [30, -5], [14, -7]], 4, walnut, 0.9), block([26, 60], [-1.2, -0.2], 1.6, horn), rod([26, -5.4], [38, -8.4], 0.6, iron),
        rod([57, -1.6, 0], [55, -1.6, 14], 1.3, steel), rod([55, -1.6, 14], [48, -1.6, 30], 0.9, steel), rod([57, -1.6, 0], [55, -1.6, -14], 1.3, steel), rod([55, -1.6, -14], [48, -1.6, -30], 0.9, steel), block([54, 59], [-5, 0.6], 4.8, cord, 0.4),
        bent([64, -2.4], 4, 0.6, 0, 360, iron), block([33, 36], [-0.4, 1], 2.4, horn, 0.4),
    ),
    moving: { string: { shape: block([47.6, 48.4], [-0.6, 0.2], 60, cord), by: [-13, 0] }, round: { shape: all(rod([36, 0.4], [56, 0.4], 0.6, straw), plate([[56, -0.8], [60, 0.4], [56, 1.6]], 0.8, iron), block([37, 42], [-0.2, 1.8], 0.8, leather)) } },
    hold: { carry: "long", grip: [27, -4], support: [46, -3.6], sight: 1.8 },
    gun: { ...ROUNDS.bolt, ...SEEN, sound: "arms:crossbow", reloadSound: "arms:bolt", speed: 62, action: "single", rate: 1, magazine: 1, reload: 3.2, kg: 4, spread: 0.4 },
})

// a pouch on two cords, whirled and let go
gun("sling", {
    called: "Sling",
    body: all(rod([0, 0, 0.7], [44, -3, 0.7], 0.45, cord), rod([0, 0, -0.7], [44, -3, -0.7], 0.45, cord), plate([[43, -4.6], [43, -1.2], [52, -1.2], [54, -3], [52, -4.8]], 5, leather, 0.8), ball([-0.6, 0], 1.2, cord)),
    moving: { round: { shape: ball([48.4, -2.2], 2.4, steel) } },
    hold: { carry: "pistol", grip: [1, 0], sight: 2 },
    gun: { ...ROUNDS.stone, ...SEEN, sticks: false, speed: 38, action: "draw", draw: 0.7, rate: 1.3, kg: 0.2, spread: 2 },
})

// a hook on a stick that makes an arm half as long again: a dart that goes through a mammoth
gun("atlatl", {
    called: "Atlatl",
    body: all(plate([[0, -1.6], [0, 0.6], [14, 1], [54, 0.4], [54, -0.8], [14, -1.4]], 2.4, walnut, 0.5), block([3, 12], [-1.8, 1], 3.2, leather, 0.5), rod([1.4, 0.6], [2.4, 2.4], 0.6, horn)),
    moving: { round: { shape: all(rod([2.4, 2.4], [112, 2.4], 0.6, straw), plate([[112, 0.8], [119, 2.4], [112, 4]], 0.8, iron), block([5, 14], [1, 3.8], 0.8, feather)), by: [-24, 3] } },
    hold: { carry: "pistol", grip: [7, -0.4], sight: 4 },
    gun: { ...ROUNDS.dart, ...SEEN, speed: 34, action: "draw", draw: 0.8, rate: 1, kg: 0.4, spread: 1.1 },
})

// a throwing axe, its head in what takes an edge: thrown whole, and picked up again
const HEADS = [["stone", "Stone", 620], ["bronze", "Bronze", 700], ["iron", "Iron", 640], ["steel", "Steel", 600]] as const
for (const [of, called, grams] of HEADS) {
    const head = art.of(of)
    thrown(`throwing_axe_${of}`, {
        called: `${called} throwing axe`,
        body: all(rod([0, 0], [34, 1], 1.1, walnut), plate([[28, 4], [34, 4.6], [35.6, 4], [35, -1.4], [37, -8.6], [27, -9.4], [29.6, -2]], 1.8, head, 0.4), plate([[26.6, -9.2], [37.2, -8.4], [36.4, -10.2], [28, -10.8]], 0.8, head), block([27.8, 29], [-1.6, 2.6], 2.4, cord)),
        hold: { carry: "pistol", grip: [5, 0], sight: 5 },
        gun: { grams: grams, mm: 40, speed: 17, action: "draw", draw: 0.45, rate: 1.4, kg: grams / 1000, spread: 1.4, effects: { muzzle: "arms:unseen", tracer: "arms:arrow_flight", impact: "arms:thud" }, sticks: true, sound: "arms:bow" },
    })
}
