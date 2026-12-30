import { err } from "../../../errors"
import type { RunningT } from "../../running"
import { checks } from "../checks"
import { Declared } from "../content/declared"
import type { Pieces } from "../game/ui"
import type { ShotContext } from "./stage"
import { isTrack, spot, type Spot, type Track } from "./track"

/** A creature in a shot: hatched for it, gone after. It stands where it's put till the shot rolls. */
export type CastDef = { readonly species: string; readonly at: Spot; readonly genes?: Record<string, number>; readonly still?: boolean }

/** Something drawn over the picture: a stock piece ("ui:title") or a mod's own (view/film/), for a time. */
export type OverDef = {
    readonly piece: string
    readonly props: Record<string, unknown>
    /** s into the shot, or a cue the action gives. Default 0. */
    readonly at: number | string
    readonly for: number
    /** Kept on a place, or one of the cast. */
    readonly pin: Spot | null
}

export type ShotDef = {
    readonly seconds: number
    readonly hour: readonly [number, number] | null
    readonly camera: Track
    readonly cast: Readonly<Record<string, CastDef>>
    readonly over: readonly OverDef[]
    readonly setup: ((c: ShotContext) => unknown) | null
    readonly action: ((c: ShotContext) => unknown) | null
}

/** One piece of the finished film: a shot, and how it comes in. */
export type CutDef = { readonly shot: string; /** s it comes in over the one before. */ readonly dissolve: number }

export type FilmDef = {
    readonly name: string
    readonly set: {
        /** The world it's shot on; the server's own when it names none. */
        readonly code: string | null
        /** Which of its bodies; where players land when it names none. */
        readonly world: string | null
        /** Where on a planet, [latitude, longitude]; where a player new to it lands when it names none. */
        readonly near: readonly [number, number] | null
        /** Where on a flat world, [x, z]. */
        readonly at: readonly [number, number] | null
        readonly scene: string | null
        readonly hour: number | null
        /** Whether the creatures that live there are about. Default false: only the cast. */
        readonly wild: boolean
    }
    readonly shots: Readonly<Record<string, ShotDef>>
    readonly cut: readonly CutDef[]
    readonly music: string | null
    /** s of black it comes up from, and goes down to. */
    readonly fade: { readonly in: number; readonly out: number }
}

const NAME = /^[a-z][a-z0-9_-]*$/
const SECONDS_MOST = 120

/** The game's own pieces for over a picture, and what each must be given. */
const STOCK: Readonly<Record<string, readonly string[]>> = { "ui:title": ["text"], "ui:caption": ["text"], "ui:label": ["text"], "ui:end": ["text"] }

/** Films — what mods declare to be filmed (sprint 207): a set, its shots and how they're cut (`content.films`). */
export function Films(opts: { running: RunningT; pieces: Pieces }) {
    return Declared<FilmDef>({ running: opts.running, what: "films", unknown: "FILM_UNKNOWN", read: (def, name) => read(def, name, opts.pieces) })
}

export type FilmsT = ReturnType<typeof Films>

function read(def: unknown, name: string, pieces: Pieces): FilmDef {
    const d = record(def, name, ["set", "shots", "cut", "music", "fade"])
    const set = record(d.set ?? {}, `${name}'s set`, ["code", "world", "near", "at", "scene", "hour", "wild"])
    if (set.near !== undefined && set.at !== undefined) throw wrong(`${name}'s set is near a latitude and longitude, or at an x and z, not both`)
    const shots = Object.fromEntries(Object.entries(record(d.shots, `${name}'s shots`)).map(([shot, s]) => {
        if (!NAME.test(shot)) throw wrong(`${name}: a shot's name is lower case, digits, - and _, not ${JSON.stringify(shot)}`)
        return [shot, shotOf(s, `${name}/${shot}`, pieces)]
    }))
    if (!Object.keys(shots).length) throw wrong(`${name} has no shots`)
    const fade = record(d.fade ?? {}, `${name}'s fade`, ["in", "out"])
    return Object.freeze({
        name: name,
        set: Object.freeze({
            code: optional(set.code, "string", `${name}'s set.code`), world: optional(set.world, "string", `${name}'s set.world`),
            near: set.near === undefined ? null : pair(set.near, `${name}'s set.near is [latitude, longitude]`), scene: optional(set.scene, "string", `${name}'s set.scene`),
            at: set.at === undefined ? null : pair(set.at, `${name}'s set.at is [x, z]`), hour: set.hour === undefined ? null : hourOf(set.hour, `${name}'s set.hour`), wild: set.wild === true,
        }),
        shots: Object.freeze(shots),
        cut: cutOf(d.cut ?? Object.keys(shots), name, shots),
        music: optional(d.music, "string", `${name}'s music`),
        fade: { in: seconds(fade.in ?? 0, `${name}'s fade.in`), out: seconds(fade.out ?? 0, `${name}'s fade.out`) },
    })
}

function shotOf(v: unknown, at: string, pieces: Pieces): ShotDef {
    const s = record(v, at, ["seconds", "hour", "camera", "cast", "over", "setup", "action"])
    const long = seconds(s.seconds, `${at}'s seconds`)
    if (!(long > 0 && long <= SECONDS_MOST)) throw wrong(`${at} lasts more than 0 and at most ${SECONDS_MOST} seconds`)
    if (!isTrack(s.camera)) throw wrong(`${at}'s camera is one of camera's moves: camera.hold, dolly, path, orbit, crane, follow`)
    const cast = Object.fromEntries(Object.entries(record(s.cast ?? {}, `${at}'s cast`)).map(([who, c]) => {
        const m = record(c, `${at}'s ${who}`, ["species", "at", "genes", "still"])
        return [who, Object.freeze({ species: checks.block(m.species), at: spot(m.at, `${at}'s ${who}'s place`), genes: m.genes as Record<string, number> | undefined, still: m.still === true })]
    }))
    const over = Array.isArray(s.over ?? []) ? (s.over ?? []) as unknown[] : [s.over]
    return Object.freeze({
        seconds: long, camera: s.camera, cast: Object.freeze(cast),
        hour: s.hour === undefined ? null : pair(Array.isArray(s.hour) ? s.hour : [s.hour, s.hour], `${at}'s hour is an hour, or [from, to]`),
        over: Object.freeze(over.map((o, i) => overOf(o, `${at}'s over ${i}`, long, pieces))),
        setup: s.setup === undefined ? null : checks.function(s.setup as ShotDef["setup"], `${at}'s setup`),
        action: s.action === undefined ? null : checks.function(s.action as ShotDef["action"], `${at}'s action`),
    })
}

function overOf(v: unknown, at: string, long: number, pieces: Pieces): OverDef {
    const o = record(v, at, ["piece", "props", "at", "for", "pin"])
    const piece = String(o.piece)
    const props = record(o.props ?? {}, `${at}'s props`)
    checks.data(props, `${at}'s props`)
    const needs = STOCK[piece]
    if (piece.startsWith("ui:")) {
        if (!needs) throw wrong(`${at}: the game has no piece ${piece} for a film: ${Object.keys(STOCK).join(", ")}`)
        const missing = needs.find(k => typeof props[k] !== "string")
        if (missing) throw wrong(`${at}: ${piece} needs its ${missing}`)
    } else if (pieces.get(piece) !== "film") {
        throw wrong(`${at}: no mod has the piece ${piece}: one for a film is view/film/<name>.vue, shown as "<prefix>:<name>"`)
    }
    const start = o.at ?? 0
    if (typeof start !== "string" && !(seconds(start, `${at}'s at`) < long)) throw wrong(`${at} comes on at ${String(start)} s, after its shot's ${long} s are over`)
    const lasts = seconds(o.for ?? long, `${at}'s for`)
    if (!(lasts > 0)) throw wrong(`${at} is up for more than 0 seconds`)
    return Object.freeze({ piece: piece, props: props, at: start as number | string, for: lasts, pin: o.pin === undefined ? null : spot(o.pin, `${at}'s pin`) })
}

function cutOf(v: unknown, name: string, shots: Readonly<Record<string, ShotDef>>): readonly CutDef[] {
    if (!Array.isArray(v) || !v.length) throw wrong(`${name}'s cut is its shots in order: ["gate", { shot: "bolt", dissolve: 0.5 }]`)
    const cuts = v.map((c: unknown, i): CutDef => {
        const r = typeof c === "string" ? { shot: c } : record(c, `${name}'s cut ${i}`, ["shot", "dissolve"])
        return { shot: String(r.shot), dissolve: seconds(Reflect.get(r, "dissolve") ?? 0, `${name}'s cut ${i}'s dissolve`) }
    })
    cuts.forEach((c, i) => {
        if (!Object.hasOwn(shots, c.shot)) throw wrong(`${name}'s cut has no shot ${JSON.stringify(c.shot)}: ${Object.keys(shots).join(", ")}`)
        if (i === 0 && c.dissolve > 0) throw wrong(`${name}'s cut: the first shot has nothing to dissolve from (its fade is the film's)`)
        const before = cuts[i - 1]
        if (before && c.dissolve > 0 && c.dissolve + before.dissolve >= Math.min(shots[c.shot]!.seconds, shots[before.shot]!.seconds))
            throw wrong(`${name}'s cut: a ${c.dissolve} s dissolve into ${c.shot} is longer than the shots it joins`)
    })
    return Object.freeze(cuts)
}

function record(v: unknown, what: string, known?: readonly string[]): Record<string, unknown> {
    if (typeof v !== "object" || v === null || Array.isArray(v)) throw wrong(`${what} is an object${known ? `: { ${known.join(", ")} }` : ""}`)
    const odd = known && Object.keys(v).find(k => !known.includes(k))
    if (odd) throw wrong(`${what} has no ${odd}: ${known.join(", ")}`)
    return v as Record<string, unknown>
}

function seconds(v: unknown, what: string): number {
    if (typeof v !== "number" || !Number.isFinite(v) || v < 0) throw wrong(`${what} is a number of seconds, not ${JSON.stringify(v)}`)
    return v
}

function hourOf(v: unknown, what: string): number {
    if (typeof v !== "number" || !Number.isFinite(v) || v < 0) throw wrong(`${what} is an hour, 0 to 24, not ${JSON.stringify(v)}`)
    return v
}

function pair(v: unknown, what: string): readonly [number, number] {
    if (!Array.isArray(v) || v.length !== 2 || !v.every(n => typeof n === "number" && Number.isFinite(n))) throw wrong(what)
    return [v[0], v[1]]
}

function optional(v: unknown, type: "string", what: string): string | null {
    if (v === undefined) return null
    if (typeof v !== type) throw wrong(`${what} is a ${type}`)
    return v as string
}

const wrong = (detail: string) => err("FILM_INVALID", { detail: detail })
