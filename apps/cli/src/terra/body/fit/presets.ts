/**
 * What an experiment starts from: a fit by name (.agents/planning/arc-agents.md). A body's senses, what it can do, and
 * what its skills may know.
 */
import type { Fitted, SenseName } from "./types"

/** What a body's eye draws unless told otherwise, px and pictures a second. */
export const EYE = { width: 320, height: 240, rate: 30 }

const some = (...names: SenseName[]): Fitted["senses"] => Object.fromEntries(names.map(name => [name, {}]))
/** What an animal has: no place, no names. The hands' and the slots' are its own body's; a line of chat is all it's told. */
const RAW = some("imu", "contact", "joints", "joint_speeds", "touch", "pain", "hearing", "interoception", "held", "slots", "chat")
/** What a language model reads: each happening in words. */
const SAID = some("interoception", "position", "chat", "hurt", "sounds", "things", "around")

export const PRESETS: Record<string, Fitted> = {
    /** Pixels, a body and nothing else: for a mind that learns its world. */
    raw: { eye: EYE, senses: RAW, muscles: true, skills: [], knows: "seen", reflexes: [], memory: false, truth: false },
    /** The same body, and every skill beside it. */
    guided: { eye: EYE, senses: RAW, muscles: true, skills: "every", knows: "seen", reflexes: "every", memory: true, truth: false },
    /** Words and numbers, no pictures: for a language model alone. */
    symbolic: { eye: null, senses: SAID, muscles: false, skills: "every", knows: "seen", reflexes: "every", memory: true, truth: false },
    /** All there is. */
    full: { eye: EYE, senses: { ...RAW, ...SAID, ...some("blocks") }, muscles: true, skills: "every", knows: "loaded", reflexes: "every", memory: true, truth: false },
}

/** Presets that are named and not built, and what each waits for. */
export const WAITING: Record<string, string> = { robot: "it needs depth and odometry, which aren't built yet: raw is the nearest" }
