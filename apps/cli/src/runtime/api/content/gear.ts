import gearTable from "../../../../../game/assets/matter/gear.json"
import armourTable from "../../../../../game/assets/world/armour.json"
import formsTable from "../../../../../game/assets/world/forms.json"
import { err } from "../../../errors"

/** What a tool, a weapon or armour can be made of, as the matter's table has it (sprint 203). */
export type GearMaterial = {
    readonly id: string
    readonly name: string
    /** wood, bone, stone, glass, metal, heavy, edge, cloth, hide, composite. */
    readonly group: string
    /** Vickers. */
    readonly hardness: number
    /** MPa. */
    readonly strength: number
    /** J/m² */
    readonly toughness: number
}

/** How a material looks, as art.material is given it: its substance or blend, and the table's look. */
export type GearLook = { readonly matter: string } & (typeof gearTable.materials)[number]["look"]

type Row = (typeof gearTable.materials)[number]
const ROWS = new Map<string, Row>(gearTable.materials.map(m => [m.id, m]))
const FORMS = new Map<string, { readonly takes: readonly string[] }>(Object.entries(formsTable.forms))
/** How armour's made: mail, plate. */
const CONSTRUCTIONS = new Map<string, { readonly takes: readonly string[] }>(Object.entries(armourTable.constructions))
const LISTED: readonly GearMaterial[] = Object.freeze(gearTable.materials.map(m =>
    Object.freeze({ id: m.id, name: m.name, group: m.group, hardness: m.hardness, strength: m.strength, toughness: m.toughness })))

/**
 * gear — the tables tools and armour are worked out from (assets/matter/gear.json, assets/world/forms.json and armour.json), the engine's own files:
 * what there is to make things of, which form or construction takes what, and how each looks. What one's like in a material is the
 * engine's to work out (library/universe/matter/gear).
 */
export const gear = {
    constructions: [...CONSTRUCTIONS.keys()] as readonly string[],
    forms: [...FORMS.keys()] as readonly string[],
    list: (): readonly GearMaterial[] => LISTED,

    get(id: unknown): GearMaterial {
        const found = LISTED.find(m => m.id === id)
        if (!found) throw err("ARGUMENT_INVALID", { detail: `there's no material ${JSON.stringify(id)}: it's one of ${[...ROWS.keys()].join(", ")}` })
        return found
    },

    /** The materials a form, or a construction of armour, can be made of. */
    taking(form: unknown): readonly GearMaterial[] {
        const f = typeof form === "string" ? FORMS.get(form) ?? CONSTRUCTIONS.get(form) : undefined
        if (!f) throw err("ARGUMENT_INVALID", { detail: `there's no form or construction ${JSON.stringify(form)}: it's one of ${[...FORMS.keys(), ...CONSTRUCTIONS.keys()].join(", ")}` })
        return LISTED.filter(m => f.takes.includes(m.id) || f.takes.includes(m.group))
    },

    look(id: unknown): GearLook {
        const row = ROWS.get(gear.get(id).id)!
        return { matter: row.of, ...row.look }
    },
}
