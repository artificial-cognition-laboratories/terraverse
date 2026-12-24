// Imbued blades (sprint 196): the forge's work on a sword, each melee blow then also doing its element's harm (the
// engine's `imbue`) and the blade worn in that element's light (an aura). A blade of each length in each element,
// drawn as the tools' swords are, its steel tinted by what's in it.
import { RULES } from "../rules"

const LEAN = -32
const hide = art.material({ matter: "wood", base: ["#3a2614", "#5e4226", "#86663e", "#a4865a"], pattern: { grain: { along: "x", scale: 0.8, lines: 0.35 } } })
const darkIron = art.material({ matter: "iron", base: ["#232222", "#323130", "#43413e", "#57544f"], metal: 0.7, rough: 0.45 })
const STEEL = {
    fire: ["#4a1a0c", "#8a3412", "#c45a1c", "#f09040", "#ffd080"],
    storm: ["#24204a", "#3e3a80", "#6a64c0", "#a8a0f0", "#e0dcff"],
    cold: ["#1a3448", "#2e5a7a", "#5a90b8", "#9ccbe8", "#e0f4ff"],
} as const

function sword(guard: number, tip: number, blade: ReturnType<typeof art.material>) {
    const from = 4.2
    return shape.union(
        shape.sphere({ at: [8.5, 0.6], r: 0.8, material: darkIron }),
        shape.capsule({ from: [8.5, 0.9], to: [8.5, 3.5], r: 0.75, material: hide }),
        shape.box({ at: [8.5, 3.85], size: [guard, 0.9, 1.4], bevel: 0.35, material: darkIron }),
        shape.prism({ points: [[7.55, from], [9.45, from], [9.3, tip - 2.2], [8.5, tip], [7.7, tip - 2.2]], depth: 0.9, bevel: 0.35, material: blade }),
    ).turn(LEAN)
}

const LENGTHS = {
    shortsword: { base: "tools:iron_shortsword", name: "shortsword", guard: 3.8, tip: 11.6 },
    longsword: { base: "tools:iron_longsword", name: "longsword", guard: 5.2, tip: 15.8 },
} as const
type Element = keyof typeof STEEL

/** Each imbued blade: the plain one it's made from, its element. */
export const BLADES = new Map<string, { from: ItemName; element: Element; harm: number }>()
for (const [form, l] of Object.entries(LENGTHS) as [keyof typeof LENGTHS, (typeof LENGTHS)[keyof typeof LENGTHS]][])
    for (const element of Object.keys(STEEL) as Element[]) {
        const def = RULES.imbue[element]
        const steel = art.material({ matter: "iron", base: [...STEEL[element]], metal: 0.8, rough: 0.3 })
        const item = content.items.create(`delve:${element}_${form}`, {
            description: `${def.name} ${l.name} (+${def.harm} ${element} a blow)`,
            shape: sword(l.guard, l.tip, steel),
            form: form,
            imbue: { element: element, harm: def.harm },
            aura: def.aura,
        })
        BLADES.set(item.name, { from: l.base as ItemName, element: element, harm: def.harm })
    }
