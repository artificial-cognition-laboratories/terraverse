import type { SceneRect } from "./types"

/**
 * The effects lab (src/client/app/shell/lab/effects, planning/sprint-183-effects.md): effects made of voxels,
 * made by eye. The engine holds the effects file and plays the open one on the stage; the page edits its
 * definition as JSON and says how it's played.
 */
export type EffectsMotion = "still" | "circle" | "throw"
export type EffectsScene = "night" | "day"

/** What the lab has: the file's effects by name, the open one's definition (JSON, as the engine wrote it), and how
 * it's played. `changed`: since the file was read or saved. */
export type EffectsState = {
    effects: string[]
    open: string
    text: string
    changed: boolean
    motion: EffectsMotion
    repeat: boolean
    copies: number
    scene: EffectsScene
    file: string
}

/** How it's going, a few times a second: voxels alive (by blend), effects still emitting, throws dropped at the cap,
 * and the CPU's ms a frame to step them and to draw them. */
export type EffectsStats = {
    voxels: number; glow: number; solid: number; playing: number; dropped: number
    stepMs: number; drawMs: number; fps: number
}

/** lab.html#effects's intents. A refusal says what was wrong (a definition's: where in it, and why). */
export type EffectsIntents = {
    "effects.state": { request: {}; response: EffectsState }
    "effects.open": { request: { name: string }; response: EffectsState }
    "effects.edit": { request: { text: string }; response: EffectsState }
    "effects.add": { request: { name: string }; response: EffectsState }
    "effects.remove": { request: {}; response: EffectsState }
    "effects.save": { request: {}; response: EffectsState }
    "effects.play": { request: {}; response: EffectsState }
    "effects.how": { request: { motion: EffectsMotion; repeat: boolean; copies: number }; response: EffectsState }
    "effects.scene": { request: { scene: EffectsScene }; response: EffectsState }
    "effects.place": { request: { rect: SceneRect | null }; response: null }
}

export type EffectsMessage = { kind: "effects" } & EffectsStats
