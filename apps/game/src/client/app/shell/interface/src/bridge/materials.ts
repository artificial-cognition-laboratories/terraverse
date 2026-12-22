/**
 * The materials lab (src/client/app/shell/lab/materials, planning/sprint-192-materials.md): what a material looks
 * like, painted from what it's made of. The page holds the material being worked on and asks the engine to paint
 * it (look::paint); ★ keeps it in look/lab/candidates.json, Save writes an ore or gem into materials.json.
 */
export type MaterialsInclusion = { mineral: string; share: number; size: number; habit: string; cluster: number }

/** A material as the tables write it: its rock, its matrix spelled out (minerals by share), grain (mm), fabric,
 * and what's grown through it. */
export type MaterialsDef = {
    id: string
    name: string
    rock: string
    matrix: Record<string, number>
    grain: number
    fabric: string
    inclusions: MaterialsInclusion[]
}

/** The painter's knobs, as looks.json keeps them. */
export type MaterialsStyle = {
    grain_px: number; grain_power: number; inclusion_px: number; inclusion_power: number
    relief: number; sheen: number; outline: number; noise: number; coverage: number; vein_scale: number
}

export type MaterialsMineral = { id: string; colour: string; lustre: string; habit: string }

/** What the tables have: each material (a rock's `rock` is itself), each mineral with a look, the kinds, the
 * style, and the kept candidates. */
export type MaterialsState = {
    entries: { id: string; name: string; rock: string }[]
    minerals: MaterialsMineral[]
    fabrics: string[]
    habits: string[]
    style: MaterialsStyle
    candidates: MaterialsDef[]
    file: string
}

/** Which block, and which of its faces: a vein runs on across blocks, so where it's painted matters. */
export type MaterialsPlace = { x: number; y: number; z: number; face: "top" | "bottom" | "north" | "south" | "east" | "west" }

/** A painted tile: size × size, RGBA bytes in base64, rows from the top. */
export type MaterialsTile = { size: number; rgba: string }

/** lab.html#materials's intents. A refusal says what was wrong with the material. */
export type MaterialsIntents = {
    "materials.state": { request: {}; response: MaterialsState }
    "materials.open": { request: { id: string }; response: MaterialsDef }
    "materials.paint": { request: { material: MaterialsDef; style: MaterialsStyle; seed: number; size: number; samples: number; place?: MaterialsPlace }; response: MaterialsTile }
    /** cols × rows blocks of a wall, each painted where it stands, as one image */
    "materials.wall": { request: { material: MaterialsDef; style: MaterialsStyle; seed: number; size: number; samples: number; cols: number; rows: number }; response: { width: number; height: number; rgba: string } }
    "materials.keep": { request: { material: MaterialsDef }; response: MaterialsState }
    "materials.unkeep": { request: { id: string }; response: MaterialsState }
    "materials.save": { request: { material: MaterialsDef }; response: MaterialsState }
    "materials.style": { request: { style: MaterialsStyle }; response: MaterialsState }
}
