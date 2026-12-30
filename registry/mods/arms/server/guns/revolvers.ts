// Revolvers: a cylinder goes on a chamber each shot. The older load a chamber at a time.
import { all, ball, block, plate, rod, taper, trigger, tube } from "../draw"
import { blackSteel, brass, bright, polymer, steel, walnut } from "../looks"
import { gun } from "../make"
import { ROUNDS } from "../rounds"

const SIXTH = [60, 0, 0] as const
/** A cylinder about its axis, `y` under the bore, its chambers' flutes cut round it. */
const cylinder = (x: readonly [number, number], y: number, r: number, m: ArtMaterial) => all(
    tube(x, y, r, m),
    ...[30, 90, 150, 210, 270, 330].map(a => {
        const s = Math.sin(a * Math.PI / 180), c = Math.cos(a * Math.PI / 180)
        return tube([x[1] - (x[1] - x[0]) * 0.6, x[1]], y + s * r * 0.98, 0.42, blackSteel, c * r * 0.98)
    }),
)
const hammer = (x: number, y: number) => ({ shape: plate([[x, y - 2.4], [x + 1.4, y - 2.4], [x + 0.9, y + 0.6], [x - 1.6, y + 1.6], [x - 1.6, y + 0.7], [x - 0.2, y]], 0.8, blackSteel), about: [x + 0.7, y - 2.4], turn: -38 } as const)
/** The curved grip of the old single actions. */
const plough = (x: number, y: number, m: ArtMaterial, w = 3.2) => plate([[x + 4, y], [x + 4.4, y - 3], [x + 2.2, y - 6.4], [x + 1.8, y - 10.4], [x - 2, y - 10.6], [x - 1.8, y - 7], [x - 0.4, y - 3.6], [x + 0.8, y]], w, m, 0.7)

// no strap over the cylinder, a rammer hinged under an eight-sided barrel, brass in its frame
gun("colt_navy", {
    called: "Colt 1851 Navy",
    body: all(
        block([14.6, 33.4], [-0.9, 0.9], 1.6, steel, 0.2), block([12.8, 17], [-3, 0.4], 2.4, steel, 0.4), rod([16, -2], [29, -1.7], 0.4, steel), block([32.2, 32.9], [0.9, 1.7], 0.8, brass),
        block([4, 8], [-3.8, 0.6], 2.6, steel, 0.4), block([6, 15.4], [-4, -3], 2.2, steel),
        plough(1.4, -2.4, walnut), plate([[5, -3.2], [6, -3.2], [5.6, -5.2], [4.4, -5]], 1.6, brass), trigger([7.4, 12], -3.8, 2.9, brass, steel),
    ),
    moving: { cylinder: { shape: cylinder([8, 12.6], -1.4, 2, steel), about: [10, -1.4], turn: SIXTH }, hammer: hammer(4.6, 0.4) },
    hold: { carry: "pistol", grip: [2.4, -7], sight: 1.7 },
    gun: { ...ROUNDS.ball36, speed: 280, action: "revolver", rate: 1.6, magazine: 6, reload: 1.9, loads: "each", kg: 1.2, spread: 0.8, sound: "arms:black_powder", reloadSound: "arms:shell_in", effects: { muzzle: "arms:powder_smoke" } },
})

gun("single_action_army", {
    called: "Single Action Army",
    body: all(
        taper([13.4, 26.4], 0, 0.95, 0.85, steel), rod([14, -1.6, 0.6], [24, -1.4, 0.6], 0.45, steel), block([25, 26], [0.8, 1.9], 0.8, steel),
        block([4.6, 7.6], [-4, 1.4], 2.6, steel, 0.4), block([5, 14], [1, 1.8], 2, steel), block([12.4, 14], [-3.6, 1.6], 2.6, steel), block([6, 14], [-4.2, -3.4], 2.2, steel),
        plough(1.6, -2.4, polymer), trigger([7.6, 12], -4, 2.9, steel, bright),
    ),
    moving: { cylinder: { shape: cylinder([7.8, 12.2], -1.2, 2.15, steel), about: [10, -1.2], turn: SIXTH }, hammer: hammer(4.8, 0.9) },
    hold: { carry: "pistol", grip: [2.6, -7], sight: 1.9 },
    gun: { ...ROUNDS.colt45, speed: 260, action: "revolver", rate: 2, magazine: 6, reload: 0.8, loads: "each", kg: 1.05, spread: 0.7, sound: "arms:magnum", reloadSound: "arms:shell_in", effects: { muzzle: "arms:powder_smoke" } },
})

// broken open at a hinge under the barrel, all six thrown out at once
gun("webley", {
    called: "Webley Mk VI",
    body: all(
        block([4.4, 8], [-4, 0.8], 2.8, steel, 0.4), block([6, 14.4], [-4.4, -3.4], 2.4, steel), block([13, 15], [-4.2, -2.4], 2.6, steel),
        plate([[2.6, -2], [6.4, -3], [5, -12], [-0.4, -11.4], [0.8, -7], [0.4, -4]], 3.2, polymer, 0.8), trigger([8, 13], -4.2, 3, steel, bright), ball([1.8, -11.9], 0.6, steel),
    ),
    moving: {
        barrel: { shape: all(block([13.4, 28], [-1, 1.2], 1.6, steel, 0.2), block([14, 22], [-2, -1], 1.6, steel), block([6, 14], [1, 2], 2, steel), cylinder([8.2, 13], -1.3, 2.3, steel), block([26.6, 27.8], [1.2, 2.8], 0.8, blackSteel), block([6, 7], [2, 2.8], 1.6, blackSteel)), about: [14, -3.4], turn: -42 },
        hammer: hammer(4.4, 0.6),
    },
    hold: { carry: "pistol", grip: [3, -7], support: [2.6, -9], sight: 2.8 },
    gun: { ...ROUNDS.webley455, speed: 190, action: "revolver", rate: 3, magazine: 6, reload: 2.6, kg: 1.1, spread: 0.7, sound: "arms:magnum", reloadSound: "arms:revolver" },
})

gun("model_29", {
    called: "Model 29",
    body: all(
        taper([13.6, 31], 0, 1.1, 1, steel), block([14, 30.6], [0.8, 1.6], 0.8, steel), block([14, 20.6], [-2.6, -0.8], 1.6, steel, 0.3), rod([15, -1.7], [20.4, -1.7], 0.4, bright),
        block([29.2, 30.6], [1.6, 2.6], 0.8, art.material({ matter: "steel", base: ["#8a2a1a", "#c0452a"] })), block([5.4, 6.6], [1.6, 2.5], 1.6, blackSteel),
        block([4.8, 8], [-4, 1.6], 2.8, steel, 0.4), block([5, 14], [1, 1.8], 2.2, steel), block([12.8, 14.4], [-4, 1.6], 2.8, steel), block([6, 14.4], [-4.4, -3.4], 2.4, steel),
        plate([[2.4, -1.6], [6, -3.2], [6.4, -5.6], [5.2, -12.2], [-0.8, -12], [0.8, -7.4], [0.6, -4.2]], 3.2, walnut, 0.8), trigger([8, 13], -4.2, 3.1, steel, bright),
    ),
    moving: { cylinder: { shape: cylinder([8.2, 12.6], -1.3, 2.35, steel), by: [0.4, -1.6, -4.4], about: [10.4, -1.3], turn: SIXTH }, hammer: hammer(4.8, 1) },
    hold: { carry: "pistol", grip: [3, -7], support: [2.6, -9], sight: 2.5 },
    gun: { ...ROUNDS.magnum44, speed: 450, action: "revolver", rate: 2.6, magazine: 6, reload: 2.7, kg: 1.4, spread: 0.45, sound: "arms:magnum", reloadSound: "arms:revolver" },
})
