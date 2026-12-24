// Delve's armour (sprint 196): three sets, each four pieces worn in their slot (the engine's `wear`), what each
// turns aside its set's and its slot's share. Shapes in sixteenths, upright, as the inventory shows them.
import { RULES } from "../rules"
import { bronze, iron, leather, trim } from "./looks"

type Material = ReturnType<typeof art.material>
const SLOT_NAMES = { head: "helm", chest: "hauberk", legs: "greaves", feet: "boots" } as const
type Slot = keyof typeof SLOT_NAMES

/** Each piece's shape, in its set's material with trim. */
const SHAPES: Record<Slot, (m: Material) => ReturnType<typeof shape.box>> = {
    head: m => shape.union(
        shape.box({ at: [8, 9], size: [10, 7, 9], bevel: 2.5, material: m }),
        shape.box({ at: [8, 5.5], size: [11, 1.5, 10], bevel: 0.5, material: trim }),
        shape.box({ at: [8, 8], size: [1.6, 6, 10.4], bevel: 0.4, material: trim }),
    ),
    chest: m => shape.union(
        shape.prism({ points: [[3, 14], [13, 14], [14.5, 11], [12, 10], [12, 2], [4, 2], [4, 10], [1.5, 11]], depth: 5, bevel: 1, material: m }),
        shape.box({ at: [8, 7.5], size: [8.4, 1.2, 5.4], bevel: 0.3, material: trim }),
    ),
    legs: m => shape.union(
        shape.box({ at: [5.5, 7], size: [4, 11, 4], bevel: 1, material: m }),
        shape.box({ at: [10.5, 7], size: [4, 11, 4], bevel: 1, material: m }),
        shape.box({ at: [8, 13], size: [10, 2.5, 4.4], bevel: 0.5, material: trim }),
    ),
    feet: m => shape.union(
        shape.box({ at: [5, 6], size: [4, 8, 4], bevel: 1, material: m }),
        shape.box({ at: [5.8, 2.5], size: [6, 3, 4.2], bevel: 1, material: m }),
        shape.box({ at: [11, 6], size: [4, 8, 4], bevel: 1, material: m }),
        shape.box({ at: [11.8, 2.5], size: [6, 3, 4.2], bevel: 1, material: m }),
    ),
}
const SETS = { leather: { name: "Leather", material: leather }, bronze: { name: "Bronze", material: bronze }, iron: { name: "Iron", material: iron } } as const
export type SetName = keyof typeof SETS

export type Piece = { item: ItemName; set: SetName; slot: Slot; armour: number }
/** Every piece, by item. */
export const PIECES = new Map<string, Piece>()

for (const [set, def] of Object.entries(SETS) as [SetName, (typeof SETS)[SetName]][])
    for (const slot of Object.keys(SLOT_NAMES) as Slot[]) {
        const armour = Math.round(RULES.armour.sets[set] * RULES.armour.slots[slot])
        const item = content.items.create(`delve:${set}_${SLOT_NAMES[slot]}`, {
            description: `${def.name} ${SLOT_NAMES[slot]} (+${armour}% armour)`,
            shape: SHAPES[slot](def.material),
            wear: slot,
        })
        PIECES.set(item.name, { item: item.name as ItemName, set: set, slot: slot, armour: armour })
    }

/** The pieces of a set, by slot. */
export const piecesOf = (set: SetName) => [...PIECES.values()].filter(p => p.set === set)
