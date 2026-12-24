// Doors (sprint 199): two blocks tall, a slab of boards along one edge of the block, swung open and shut by a
// right-click. The engine makes the rest: it faces whoever places it, hinged at the side they aim at (the right-hinged
// one is its mirror image, so the handle stays across from the hinge), and both halves go together.
//
// Each door is drawn as one picture 16 across and 32 high, a function of where on it: its lower half's face is
// the bottom 16 rows, its upper half's the top. Its icon is the door small, drawn on its own.

export {} // a module: its names are its own

type Ramp = readonly string[]
type Door = { ramp: Ramp; frame: string; panel: string; description: string; matter: string; share: number }

const IRON = { k: "#3d3a36", l: "#77736b" } as const
const GLASS = { g: "#a3b8bd", h: "#cfdde0" } as const

/** Each wood's look, as a door's boards are: its ramp, its frame and a panel's lit edge. */
const WOODS = {
    oak: { ramp: ["#a8743f", "#b5824a", "#c0905a", "#c99b63"], frame: "#7a4f2a", panel: "#d2a86f", name: "Oak" },
    spruce: { ramp: ["#6e4a2b", "#7a5532", "#86603a", "#906a41"], frame: "#4a301a", panel: "#9c774c", name: "Spruce" },
    birch: { ramp: ["#d2bd8e", "#dac698", "#e1cea2", "#e8d6ad"], frame: "#a88f62", panel: "#efe0bb", name: "Birch" },
    dark: { ramp: ["#4e321b", "#5a3a20", "#66442a", "#704c2f"], frame: "#33200f", panel: "#7d5735", name: "Dark wood" },
} as const

/**
 * A door's styles (sprint 201): its face as a function of where on it, and its pattern in the grid (p its wood's
 * planks, s a stick, g glass). "door" is the glazed one, four panes over two panels; a plank door is boards and
 * ledges; a panelled door four raised panels.
 */
type Style = "glazed" | "plank" | "panelled"
const STYLES: Readonly<Record<Style, { suffix: string; describe: string; pattern: readonly string[] }>> = {
    glazed: { suffix: "door", describe: "door", pattern: ["pp", "pp", "pp"] },
    plank: { suffix: "plank_door", describe: "plank door", pattern: ["ps", "pp", "pp"] },
    panelled: { suffix: "panelled_door", describe: "panelled door", pattern: ["pp", "ss", "pp"] },
}

const DOORS: Readonly<Record<string, Door & { style: Style; pattern: readonly string[] | null; wood: string | null }>> = {
    ...Object.fromEntries(Object.entries(WOODS).flatMap(([wood, w]) => (Object.entries(STYLES) as [Style, typeof STYLES[Style]][]).map(([style, st]) =>
        [`${wood}_${st.suffix}`, { ramp: w.ramp, frame: w.frame, panel: w.panel, description: `${w.name} ${st.describe}`, matter: "wood", share: 0.18,
            style: style, pattern: st.pattern, wood: `materials:${wood}_planks` }]))),
    // sheet iron on a frame: a slab three sixteenths thick, but most of it air between its skins
    iron_door: { ramp: ["#605e56", "#6b6960", "#77746a", "#7d7a6f"], frame: "#3d3b37", panel: "#9b978a", description: "Iron door", matter: "iron", share: 0.06,
        style: "glazed", pattern: null, wood: null },
}

/**
 * What's at (x, y) on a door, y from its top (0–31): F its frame and rails, h and g glass, k and l the iron handle, p
 * a panel's lit edge, "." the boards.
 */
function at(style: Style, x: number, y: number): string {
    if (x === 0 || x === 15 || y === 0 || y === 31) return "F"
    if (style === "plank") return plank(x, y)
    if (style === "panelled") return y < 16 ? panels(x, y, 2, 13) : handle(x, y - 16) ?? panels(x, y - 16, 2, 13)
    if (y < 16) return upper(x, y)
    return lower(x, y - 16)
}

// boards standing, a seam every four, two ledges across, the handle at the right
function plank(x: number, y: number): string {
    const h = y >= 16 ? handle(x, y - 16) : null
    if (h) return h
    if (y === 4 || y === 5 || y === 26 || y === 27) return "F"
    return x % 4 === 0 ? "F" : "."
}

// the iron handle at the right of the lower half
function handle(x: number, y: number): string | null {
    return x >= 12 && x <= 13 && y >= 1 && y <= 3 ? (x === 12 && y === 1 ? "l" : "k") : null
}

// two raised panels side by side in a half, y0 to y1 down it
function panels(x: number, y: number, y0: number, y1: number): string {
    if (y < y0 || y > y1 || x < 2 || x > 13) return "."
    const left = x <= 7, x0 = left ? 2 : 8, x1 = left ? 7 : 13
    if (x === x0 || x === x1 || y === y0 || y === y1) return "F"
    return x === x0 + 1 || y === y0 + 1 ? "p" : "."
}

// four panes in a frame, and a rail across under them
function upper(x: number, y: number): string {
    if (y === 14) return "F"
    if (x < 3 || x > 12 || y < 3 || y > 11) return "."
    if (x === 3 || x === 12 || x === 7 || x === 8 || y === 3 || y === 7 || y === 11) return "F"
    // each pane lit at its top-left corner
    const u = x - (x < 7 ? 4 : 9), v = y - (y < 7 ? 4 : 8)
    return u + v <= 1 ? "h" : "g"
}

// the handle at the right, above two raised panels
function lower(x: number, y: number): string {
    if (x >= 12 && x <= 13 && y >= 1 && y <= 3) return x === 12 && y === 1 ? "l" : "k"
    if (y < 5 || y > 13 || x < 2 || x > 13) return "."
    const left = x <= 7, x0 = left ? 2 : 8, x1 = left ? 7 : 13
    if (x === x0 || x === x1 || y === 5 || y === 13) return "F"
    return x === x0 + 1 || y === 6 ? "p" : "."
}

function rows(style: Style, y0: number): string[] {
    return Array.from({ length: 16 }, (_, y) => Array.from({ length: 16 }, (_, x) => at(style, x, y0 + y)).join(""))
}

/** The door whole in the icon, 11 across and 16 high in its middle: a window of four panes, the handle, one panel. */
function iconRows(style: Style): string[] {
    return Array.from({ length: 16 }, (_, y) => Array.from({ length: 16 }, (_, x) => (x < 3 || x > 13 ? "." : iconAt(style, x - 3, y))).join(""))
}

function iconAt(style: Style, x: number, y: number): string {
    if (x === 0 || x === 10 || y === 0 || y === 15) return "F"
    if (style === "plank") return x === 8 && (y === 9 || y === 10) ? (y === 9 ? "l" : "k") : y === 3 || y === 12 || x % 3 === 0 ? "F" : "w"
    if (style === "panelled" && x >= 2 && x <= 8 && y >= 2 && y <= 7) return x === 2 || x === 8 || y === 2 || y === 7 ? "F" : y === 3 ? "p" : "w"
    if (x >= 2 && x <= 8 && y >= 2 && y <= 8 && style === "glazed") {
        if (x === 2 || x === 5 || x === 8 || y === 2 || y === 5 || y === 8) return "F"
        return x === 3 || x === 6 ? (y === 3 || y === 6 ? "h" : "g") : "g"
    }
    if (x === 8 && (y === 10 || y === 11)) return y === 10 ? "l" : "k"
    if (x >= 2 && x <= 8 && y >= 12 && y <= 14) return y === 13 && x > 2 && x < 8 ? "p" : "F"
    return "w"
}

for (const [i, [name, d]] of Object.entries(DOORS).entries()) {
    const palette = { F: d.frame, p: d.panel, ...GLASS, ...IRON }
    // boards standing up, as a door's are
    const boards = { grain: [...d.ramp], along: "y" as const, seed: 41 + i }
    const half = (y0: number) => art.texture({ palette: palette, layers: [boards, { rows: rows(d.style, y0) }] })
    const edge = art.texture({ palette: { F: d.frame }, layers: [{ grain: [...d.ramp], along: "x", seed: 47 + i }] })
    content.blocks.create(`materials:${name}`, {
        matter: d.matter,
        share: d.share, // a slab three sixteenths thick
        description: d.description,
        texture: {
            lower: { top: edge, bottom: edge, sides: half(16) },
            upper: { top: edge, bottom: edge, sides: half(0) },
        },
        icon: art.texture({ palette: { ...palette, w: d.ramp[2]! }, rows: iconRows(d.style) }),
        box: [0, 0, 0, 16, 16, 3],
        swings: true,
        height: 2,
    })
    if (d.pattern && d.wood)
        content.recipes.create({ makes: `materials:${name}` as BlockName, count: 3, pattern: d.pattern, key: { p: d.wood as BlockName, s: "core:stick" } })
}
