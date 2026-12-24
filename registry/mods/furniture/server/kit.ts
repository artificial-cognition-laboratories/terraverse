// The furniture kit (sprint 201): the four woods, the parts a design's made of, and `each`, which declares a design in
// every wood. A design is written once, as parts of a wood; the woods table multiplies it, so oak, spruce, birch and
// dark sets read alike. Shapes are in sixteenths, x right, y up, z toward you (the front, turned to whoever places it).
// TEMP(2026-12-24): every wood is "wood" until assets/matter has oak, spruce and birch apart.

type Ramp = readonly [string, string, string, string, string]

/** A wood, as a design uses it: boards (and a darker board beside them), posts standing up, battens running back. */
export type Wood = {
    readonly id: string
    readonly name: string
    readonly planks: BlockName
    readonly board: ArtMaterial
    readonly boardDark: ArtMaterial
    readonly up: ArtMaterial
    readonly across: ArtMaterial
}

/** A colour a share darker. */
function shade(hex: string, by: number): string {
    const n = parseInt(hex.slice(1), 16)
    const c = [n >> 16, (n >> 8) & 0xff, n & 0xff].map(v => Math.round(v * (1 - by)))
    return `#${c.map(v => v.toString(16).padStart(2, "0")).join("")}`
}

function wood(id: string, name: string, ramp: Ramp): Wood {
    const grain = (along: "x" | "y" | "z", base: readonly string[], scale: number) =>
        art.material({ matter: "wood", base: [...base], pattern: { grain: { along: along, scale: scale, wobble: 0.35 } } })
    const darker = ramp.map(c => shade(c, 0.1))
    return {
        id: id, name: name, planks: `materials:${id}_planks` as BlockName,
        board: grain("x", ramp, 2.5), boardDark: grain("x", darker, 2.5),
        up: grain("y", darker.slice(0, 4), 2), across: grain("z", darker.slice(0, 4), 2),
    }
}

export const WOODS: readonly Wood[] = [
    wood("oak", "Oak", ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"]),
    wood("spruce", "Spruce", ["#4a2e1a", "#6e4a2b", "#86603a", "#9a7046", "#ad8153"]),
    wood("birch", "Birch", ["#8a7552", "#b9a274", "#d2bd8e", "#e1cea2", "#ecdcb5"]),
    wood("dark", "Dark wood", ["#24160b", "#33200f", "#4e321b", "#5a3a20", "#6a4628"]),
]

export const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })

/** The parts designs are made of. `w` across is the piece's width in x (16 a block), `d` its depth in z. */
export const part = {
    /** Four legs `t` thick, `h` tall from `y`, set `inset` in from the corners of a w × d footprint. */
    legs(m: ArtMaterial, o: { h: number; t?: number; inset?: number; w?: number; d?: number; y?: number }): Shape {
        const t = o.t ?? 1.5, i = (o.inset ?? 1) + t / 2, w = o.w ?? 16, d = o.d ?? 16, y = o.y ?? 0
        return shape.union(...[[i, i], [w - i, i], [i, d - i], [w - i, d - i]].map(([x, z]) => box([x!, y + o.h / 2, z!], [t, o.h, t], m)))
    },
    /** A top of boards side by side, running along x, light and dark by turns: `h` thick, its top at `y`. */
    top(wd: Wood, o: { y: number; h?: number; boards?: number; w?: number; d?: number; inset?: number }): Shape {
        const h = o.h ?? 1, n = o.boards ?? 3, w = o.w ?? 16, d = o.d ?? 16, i = o.inset ?? 0
        const each = (d - 2 * i) / n
        return shape.union(...Array.from({ length: n }, (_, k) =>
            box([w / 2, o.y - h / 2, i + each * (k + 0.5)], [w - 2 * i, h, each], k % 2 ? wd.boardDark : wd.board)))
    },
    /** Rails under a top, round a w × d footprint `inset` in, `h` deep with their top at `y`. */
    rails(m: ArtMaterial, o: { y: number; h?: number; inset?: number; w?: number; d?: number }): Shape {
        const h = o.h ?? 1.5, i = (o.inset ?? 1.5) + 0.5, w = o.w ?? 16, d = o.d ?? 16, y = o.y - h / 2
        return shape.union(box([w / 2, y, i], [w - 2 * i, h, 1], m), box([w / 2, y, d - i], [w - 2 * i, h, 1], m),
            box([i, y, d / 2], [1, h, d - 2 * i], m), box([w - i, y, d / 2], [1, h, d - 2 * i], m))
    },
    /** A panel of upright boards: a cupboard's side or door, a chair's back. */
    panel(wd: Wood, at: ShapeVec, size: ShapeVec): Shape {
        return box(at, size, wd.up)
    },
}

/** What a design declares beside its shape: anything a block takes but what the wood and its name say. */
type Rest = Omit<BlockDef, "shape" | "description" | "matter">

/**
 * A design in every wood: `furniture:<wood>_<name>`, called "<Wood> <describe>", drawn by `design`, made in the grid
 * by `pattern` from that wood's planks (`p`) and anything in `key` (`s` is a stick; a key may say what it takes of the
 * same wood: its chest).
 */
export function each(o: { name: string; describe: string; design: (w: Wood) => Shape; pattern: readonly string[];
    count?: number; key?: Readonly<Record<string, RecipeThing>> | ((w: Wood) => Readonly<Record<string, RecipeThing>>); rest?: Rest | ((w: Wood) => Rest) }) {
    for (const w of WOODS) {
        const name = `furniture:${w.id}_${o.name}` as const
        content.blocks.create(name, { matter: "wood", description: `${w.name} ${o.describe}`, shape: o.design(w), ...(typeof o.rest === "function" ? o.rest(w) : o.rest) })
        content.recipes.create({ makes: name as BlockName, count: o.count ?? 1, pattern: o.pattern,
            key: { p: w.planks, s: "core:stick", ...(typeof o.key === "function" ? o.key(w) : o.key) } })
    }
}
