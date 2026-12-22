import type { SceneRect } from "./types"

/**
 * The herbgen lab (src/client/app/shell/lab/herbgen, planning/sprint-193-herbs.md): the small plants of the quarter
 * grid painted from their genes. The page holds the herb being worked on and shows each stage's sprite itself
 * (herbgen.paint); the engine draws it as the game does under the page (herbgen.show, in herbgen.place's box).
 * Save writes it into assets/world/herbs.json and bakes crops.json and the textures.
 */

/** A herb as herbs.json writes it: its id, name and genes (only what differs from a herb's defaults), and the crop
 * table's own fields in `game`, kept as written. */
export type Herb = { id: string; name: string; habit: string; game?: Record<string, unknown> } & Record<string, unknown>

/** One gene: a number in a range, a whole number, a colour ("#rrggbb") or one of its choices. */
export type HerbGene = { id: string; label: string; kind: "number" | "whole" | "colour" | "choice"; lo: number; hi: number; choices: string[] }

export type HerbgenState = {
    genes: HerbGene[]
    herbs: { id: string; name: string; habit: string }[]
    file: string
    pixels: number
}

/** A picture: its size, its RGBA bytes in base64, rows from the top. */
export type HerbPicture = { width: number; height: number; rgba: string }
export type HerbPainted = { stages: (HerbPicture & { phase: string; quarters: number })[]; produce: HerbPicture; seed: HerbPicture }

export type HerbLayout = "single" | "field" | "rows"

/** lab.html#herbgen's intents. A refused herb says which gene was wrong. */
export type HerbgenIntents = {
    "herbgen.state": { request: {}; response: HerbgenState }
    "herbgen.open": { request: { id: string }; response: Herb }
    "herbgen.paint": { request: { herb: Herb }; response: HerbPainted }
    /** what the engine draws: one plant, a field of them at `stage` (-1: grown), or a row of each stage */
    "herbgen.show": { request: { herb: Herb; layout: HerbLayout; stage: number }; response: null }
    "herbgen.place": { request: { rect: SceneRect | null }; response: null }
    "herbgen.save": { request: { herb: Herb }; response: HerbgenState }
}
