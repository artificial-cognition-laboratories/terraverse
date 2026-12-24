// The stock forms any block is taken in (sprint 197): a stair of it, a slab. The table is the engine's and the scene
// API's (assets/misc/forms.json): what's drawn here is what's placed.
import table from "../../../../../../../assets/misc/forms.json"

/** The forms a player takes a block in, each a block of its own in the catalogue, in the order it lists them after the
 * block whole. The smaller forms (a panel, a post) are only laid by scenes for now: the engine refuses them in hand. */
export const FORMS = ["slab", "stairs"] as const
export type FormName = (typeof FORMS)[number]

const TITLES: Readonly<Record<string, string>> = {
    slab: "Slab", stairs: "Stairs", panel: "Panel", post: "Post", beam: "Beam", half: "Half", plate: "Plate", pane: "Pane",
}
// what a search says meaning each ("stair", "slabs")
const SAID: Readonly<Record<string, FormName>> = Object.fromEntries(
    FORMS.flatMap((f) => [[f, f], [f.endsWith("s") ? f.slice(0, -1) : `${f}s`, f]]),
)

export const forms = {
    title: (form: string): string => TITLES[form] ?? form,
    /** "Slate bricks" in a form: "Slate bricks stairs". */
    describe: (description: string, form: string | null): string => (form ? `${description} ${forms.title(form).toLowerCase()}` : description),
    /** Its 64 quarters (bit x + 4z + 16y), as it's drawn: made facing north, the way it's shown. */
    quarters(form: string): bigint | null {
        const hex = (table.forms as Record<string, Record<string, string>>)[form]?.north
        return hex ? BigInt(`0x${hex}`) : null
    },
    /** How much of a block it is (a slab half): what a stack of it weighs, of the block's. */
    share(form: string | null): number {
        const q = form ? forms.quarters(form) : null
        if (q === null) return 1
        let n = 0
        for (let v = q; v; v &= v - 1n) n++
        return n / 64
    },
    /** A search split into the form it names, if any, and the rest of it: "slate stairs" → stairs, "slate". */
    search(query: string): { form: FormName | null; rest: string } {
        const words = query.trim().toLowerCase().split(/\s+/).filter(Boolean)
        const at = words.findIndex((w) => SAID[w] !== undefined)
        if (at < 0) return { form: null, rest: words.join(" ") }
        return { form: SAID[words[at]!]!, rest: words.filter((_, i) => i !== at).join(" ") }
    },
}
