// What every gun's loaded with: real cartridges, shared by the guns that took them. A round's bullet is here once (its
// weight and width); how fast it leaves is the gun's, by its barrel. Each is seen as itself: its case, its bullet, its size.
import { all, at, rod, tube } from "./draw"
import { brass, copper, green, hull, iron, lead, olive, steel, straw, paper, feather, red } from "./looks"

type Bullet = { readonly round: `arms:${string}`; readonly grams: number; readonly mm: number }

/** A cartridge stood up, drawn as if it were 12 cm: `long` over `wide`, how much of it's bullet, and what of. */
function cartridge(wide: number, share: number, tip: ArtMaterial, neck = wide, casing = brass) {
    const L = 12, w = L * wide, mid = L * (1 - share)
    return all(
        rod([0, 0], [0, 0.4], w / 2 + 0.35, casing),
        rod([0, 0.6], [0, mid * 0.8], w / 2, casing),
        rod([0, mid * 0.8], [0, mid], L * neck / 2, casing),
        shape.capsule({ from: at(0, mid), to: at(0, L), r: L * neck / 2 * 0.9 * 0.16, r2: Math.max(L * neck * 0.12 * 0.16, 0.05), material: tip }),
    ).turn(-32, [0, 0])
}

function round(name: string, called: string, grams: number, mm: number, picture: Shape): Bullet {
    content.items.create(`arms:${name}`, { description: called, icon: art.icon(picture), tags: ["ammunition"] })
    return { round: `arms:${name}`, grams: grams, mm: mm }
}

const ball = (r: number) => all(rod([0, 0], [0, 0.01], r, lead), rod([r * 1.6, -r * 0.7], [r * 1.6, -r * 0.7 + 0.01], r * 0.8, lead), rod([-r * 1.5, -r * 0.6], [-r * 1.5, -r * 0.6 + 0.01], r * 0.85, lead))
/** An arrow on its way up to the right: its shaft, its head, its fletching. */
const arrow = (long: number, head: ArtMaterial, vane: ArtMaterial) => all(
    rod([0, 0], [long, 0], 0.55, straw), shape.prism({ points: [[long, -1.5], [long + 5, 0], [long, 1.5]].map(([x, y]) => at(x!, y!) as readonly [number, number]), depth: 0.2, material: head }),
    shape.prism({ points: [[1, 0], [0, 2], [7, 2], [9, 0], [7, -2], [0, -2]].map(([x, y]) => at(x!, y!) as readonly [number, number]), depth: 0.12, material: vane }),
).turn(45, [0, 0])

export const ROUNDS = {
    // strung
    arrow: round("arrow", "Arrow", 26, 8, arrow(34, iron, feather)),
    bolt: round("bolt", "Crossbow bolt", 38, 11, arrow(20, iron, feather)),
    dart: round("dart", "Atlatl dart", 95, 10, arrow(44, iron, feather)),
    stone: round("sling_stone", "Sling stone", 60, 36, ball(3)),
    // black powder: a paper cartridge, its ball and its powder together
    musket: round("musket_ball", "Musket cartridge", 32, 17.5, all(rod([0, 0], [0, 7], 1.7, paper), rod([0, 8], [0, 8.6], 1.75, lead)).turn(-32, [0, 0])),
    rifleBall: round("rifle_ball", "Rifle ball cartridge", 22.7, 15.6, all(rod([0, 0], [0, 6.5], 1.5, paper), rod([0, 7.4], [0, 7.8], 1.5, lead)).turn(-32, [0, 0])),
    pistolBall: round("pistol_ball", "Pistol ball cartridge", 15.5, 14, all(rod([0, 0], [0, 4.5], 1.4, paper), rod([0, 5.4], [0, 5.8], 1.45, lead)).turn(-32, [0, 0])),
    minie: round("minie_ball", "Minié cartridge", 32.4, 14.7, all(rod([0, 0], [0, 7], 1.5, paper), rod([0, 7.4], [0, 9.4], 1.5, lead)).turn(-32, [0, 0])),
    ball36: round("36_ball", ".36 ball and cap", 5.2, 9.5, ball(2.4)),
    // frontier
    colt45: round("45_colt", ".45 Colt", 16.5, 11.5, cartridge(0.3, 0.24, lead)),
    wcf44: round("44_wcf", ".44-40", 13, 10.9, cartridge(0.3, 0.26, lead, 0.28)),
    gov4570: round("45_70", ".45-70", 26.2, 11.6, cartridge(0.19, 0.24, lead)),
    // pistols
    acp45: round("45_acp", ".45 ACP", 14.9, 11.5, cartridge(0.37, 0.32, copper)),
    para9: round("9mm", "9 mm Parabellum", 8, 9, cartridge(0.33, 0.34, copper)),
    webley455: round("455_webley", ".455 Webley", 17.2, 11.5, cartridge(0.37, 0.36, lead)),
    tokarev: round("762x25", "7.62 × 25 mm", 5.5, 7.8, cartridge(0.28, 0.28, copper, 0.22)),
    magnum44: round("44_magnum", ".44 Magnum", 15.6, 10.9, cartridge(0.28, 0.24, copper)),
    ae50: round("50_ae", ".50 AE", 19.4, 12.7, cartridge(0.34, 0.26, copper)),
    fn57: round("57x28", "5.7 × 28 mm", 2, 5.7, cartridge(0.2, 0.3, green, 0.14)),
    // rifles
    mauser792: round("792_mauser", "7.92 × 57 mm", 12.8, 8.2, cartridge(0.15, 0.32, copper, 0.11)),
    russian54: round("762x54r", "7.62 × 54 mm R", 9.6, 7.9, cartridge(0.16, 0.32, copper, 0.11)),
    british303: round("303_british", ".303 British", 11.3, 7.9, cartridge(0.15, 0.3, copper, 0.11)),
    springfield: round("30_06", ".30-06", 9.8, 7.8, cartridge(0.14, 0.28, copper, 0.1)),
    carbine30: round("30_carbine", ".30 Carbine", 7.1, 7.8, cartridge(0.21, 0.26, copper)),
    kurz: round("792_kurz", "7.92 × 33 mm", 8.1, 8.2, cartridge(0.24, 0.34, copper, 0.17)),
    russian39: round("762x39", "7.62 × 39 mm", 7.9, 7.9, cartridge(0.2, 0.32, copper, 0.14)),
    nato556: round("556_nato", "5.56 × 45 mm", 4, 5.7, cartridge(0.17, 0.24, green, 0.11)),
    nato762: round("762_nato", "7.62 × 51 mm", 9.5, 7.8, cartridge(0.17, 0.3, copper, 0.12)),
    lapua: round("338_lapua", ".338 Lapua", 16.2, 8.6, cartridge(0.16, 0.28, copper, 0.1)),
    bmg50: round("50_bmg", ".50 BMG", 42, 13, cartridge(0.15, 0.28, copper, 0.1)),
    // smoothbore: a pellet of double-ought, nine a shell
    gauge12: round("12_gauge", "12 gauge shell", 3.5, 8.4, all(rod([0, 0], [0, 2.2], 2.35, brass), rod([0, 2.6], [0, 8.6], 2.1, hull)).turn(-32, [0, 0])),
    // what bursts
    rocket: round("bazooka_rocket", "2.36 in rocket", 1540, 60, all(tube([0, 26], 0, 1.4, olive), tube([26, 38], 0, 3, olive), rod([38, 0], [44, 0], 1.6, olive), shape.box({ at: at(2.5, 0), size: [0.9, 1.4, 0.2], material: steel })).turn(40, [0, 0])),
    pg7: round("pg7", "PG-7 rocket", 2600, 85, all(tube([0, 26], 0, 1.8, straw), tube([26, 34], 0, 2.4, olive), rod([36, 0], [41, 0], 4, olive), rod([41, 0], [50, 0], 2, olive)).turn(40, [0, 0])),
    grenade40: round("40mm_grenade", "40 mm grenade", 230, 40, all(tube([0, 6], 0, 2.4, brass), rod([6, 0], [8.6, 0], 2.1, green), rod([8.8, 0], [9.6, 0], 1.6, steel)).turn(58, [0, 0])),
    fuel: round("flame_fuel", "Thickened fuel", 90, 60, all(shape.box({ at: at(0, 0), size: [1.7, 2.1, 0.8], bevel: 0.2, material: olive }), shape.box({ at: at(-2.6, 8), size: [0.4, 0.5, 0.4], material: steel }), shape.box({ at: at(0, 0, 3), size: [1, 0.35, 0.2], material: red }))),
} as const
