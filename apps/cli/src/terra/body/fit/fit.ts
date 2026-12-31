import { EYE, PRESETS, WAITING } from "./presets"
import { SENSES, type Fitted, type SenseFit, type SenseName } from "./types"

/** The senses that are numbers: they take noise, and truth is stamped beside their readings. */
const MEASURED: ReadonlySet<SenseName> = new Set(["imu", "contact", "interoception", "position", "joints", "joint_speeds", "touch", "pain", "held", "slots"])
/** Those that come as they happen: a rate would lose some. */
const COMES: ReadonlySet<SenseName> = new Set(["chat", "pain", "hurt", "sounds", "things", "around"])

/** A fit that can't be given, and why: what's asked for is refused, never dropped. */
export class FitRefused extends Error {}

/**
 * fit — what an experiment asked for (a preset's name, or an object over one), read into exactly what a body is given.
 * A pure pair: `read` resolves it, or throws FitRefused naming what's wrong; `engine` writes it as the engine takes it.
 */
export const fit = {
    /** `asked` as it came: null (none asked: `full`), a preset's name, or { base, senses, acts, knows, record }. */
    read(asked: unknown): Fitted {
        if (asked === null || asked === undefined) return preset("full")
        if (typeof asked === "string") return preset(asked)
        const f = object(asked, "a fit", ["base", "senses", "acts", "knows", "record"])
        const base = preset(f.base === undefined ? "full" : text(f.base, "base"))
        const senses = f.senses === undefined ? {} : object(f.senses, "senses", ["eye", ...SENSES])
        const acts = f.acts === undefined ? {} : object(f.acts, "acts", ["muscles", "skills", "reflexes", "memory"])
        const out: Fitted = {
            eye: senses.eye === undefined ? base.eye : eye(senses.eye),
            senses: sensesOf(base.senses, senses),
            muscles: acts.muscles === undefined ? base.muscles : flag(acts.muscles, "acts.muscles"),
            skills: acts.skills === undefined ? base.skills : names(acts.skills, "acts.skills"),
            reflexes: acts.reflexes === undefined ? base.reflexes : names(acts.reflexes, "acts.reflexes"),
            memory: acts.memory === undefined ? base.memory : flag(acts.memory, "acts.memory"),
            knows: f.knows === undefined ? base.knows : known(f.knows),
            truth: f.record === undefined ? base.truth : record(f.record),
        }
        if (out.truth && !Object.keys(out.senses).some(name => MEASURED.has(name as SenseName))) {
            refuse(`truth is kept beside a measured sense's readings, and this fit has none: give it one of ${[...MEASURED].join(", ")}`)
        }
        return out
    },

    /** As the engine takes it: `--fit`'s JSON. What it's to have all of is left out. */
    engine(f: Fitted): string {
        return JSON.stringify({ eye: f.eye, senses: f.senses, muscles: f.muscles, ...(f.skills === "every" ? {} : { skills: f.skills }), ...(f.reflexes === "every" ? {} : { reflexes: f.reflexes }), memory: f.memory, knows: f.knows, truth: f.truth })
    },
}

function preset(name: string): Fitted {
    if (Object.hasOwn(WAITING, name)) refuse(`${name} isn't wired yet: ${WAITING[name]}`)
    if (!Object.hasOwn(PRESETS, name)) refuse(`there's no fit called ${name}: ${Object.keys(PRESETS).join(", ")}`)
    return structuredClone(PRESETS[name]!)
}

function sensesOf(base: Fitted["senses"], asked: Record<string, unknown>): Fitted["senses"] {
    const out = { ...base }
    for (const name of SENSES) {
        const v = asked[name]
        if (v === undefined) continue
        if (v === false) delete out[name]
        else out[name] = v === true ? (base[name] ?? {}) : sense(v, name)
    }
    return out
}

function sense(v: unknown, name: SenseName): SenseFit {
    const f = object(v, name, ["rate", "noise"])
    if (f.noise !== undefined && !MEASURED.has(name)) refuse(`${name} isn't numbers: it can't have noise`)
    if (f.rate !== undefined && COMES.has(name)) refuse(`${name} comes as it happens: it has no rate`)
    return {
        ...(f.rate === undefined ? {} : { rate: number(f.rate, `${name}.rate`, 0.01, 60) }),
        ...(f.noise === undefined ? {} : { noise: number(f.noise, `${name}.noise`, 0, 1e6) }),
    }
}

function eye(v: unknown): Fitted["eye"] {
    if (v === false || v === null) return null
    if (v === true) return { ...EYE }
    const f = object(v, "eye", ["size", "rate"])
    const rate = f.rate === undefined ? EYE.rate : number(f.rate, "eye.rate", 0.1, 60)
    if (f.size === undefined) return { ...EYE, rate: rate }
    if (!Array.isArray(f.size) || f.size.length !== 2) return refuse("eye.size is [width, height], pixels")
    const [width, height] = f.size.map(n => number(n, "eye.size", 16, 4096))
    if (!Number.isInteger(width) || !Number.isInteger(height)) refuse("eye.size is whole pixels")
    return { width: width!, height: height!, rate: rate }
}

/** true: every one; false: none; or their names, which the engine knows. */
function names(v: unknown, what: string): Fitted["skills"] {
    if (v === true) return "every"
    if (v === false) return []
    if (!Array.isArray(v)) return refuse(`${what} is a list of names, or true for every one`)
    return v.map(name => text(name, `one of ${what}`))
}

function known(v: unknown): Fitted["knows"] {
    return v === "seen" || v === "loaded" ? v : refuse(`knows is "seen" or "loaded", not ${JSON.stringify(v)}`)
}

function record(v: unknown): boolean {
    if (!Array.isArray(v)) return refuse('record is a list: ["truth"]')
    for (const what of v) if (what !== "truth") refuse(`there's nothing to record called ${JSON.stringify(what)}: only truth`)
    return v.length > 0
}

function object(v: unknown, what: string, keys: readonly string[]): Record<string, unknown> {
    if (typeof v !== "object" || v === null || Array.isArray(v)) return refuse(`${what} is an object, not ${JSON.stringify(v)}`)
    for (const key of Object.keys(v)) if (!keys.includes(key)) refuse(`${what} has no ${key}: it takes ${keys.join(", ")}`)
    return Object.fromEntries(Object.entries(v))
}

function flag(v: unknown, what: string): boolean {
    return typeof v === "boolean" ? v : refuse(`${what} is true or false`)
}

function text(v: unknown, what: string): string {
    return typeof v === "string" ? v : refuse(`${what} is text, not ${JSON.stringify(v)}`)
}

function number(v: unknown, what: string, low: number, high: number): number {
    return typeof v === "number" && v >= low && v <= high ? v : refuse(`${what} is a number from ${low} to ${high}, not ${JSON.stringify(v)}`)
}

function refuse(why: string): never {
    throw new FitRefused(`the fit: ${why}`)
}
