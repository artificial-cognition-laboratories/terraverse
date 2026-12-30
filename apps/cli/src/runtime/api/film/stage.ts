import { err } from "../../../errors"
import type { ChannelT, Happening } from "../../channel"
import { Call } from "../../wire"
import type { Body } from "../game/bodies"
import type { Player } from "../game/players"
import type { World } from "../game/worlds"
import type { FilmDef, OverDef, ShotDef } from "./films"
import { apart, type Spot, type Vec3 } from "./track"

/** What a scene gives a film: its points by name. */
export type Marks = { point(name: string): Vec3 }
/** Where a film's shot: its origin in the world, and its scene there if it has one. */
export type SetT = { readonly world: World; readonly origin: Vec3; readonly scene: Marks | null }
/** How a shot's kept when it's filmed (client/app/film/order.h: Take). */
export type Take = { readonly out: string; readonly size: readonly [number, number]; readonly fps: number; readonly sub: number; readonly shutter: number; readonly graphics: boolean; readonly only?: readonly number[] }
/** What there was to say of a shot, once it's over. */
export type Report = {
    readonly skipped: boolean
    /** Frames kept with something still on its way. */
    readonly late: number
    /** s at which the camera was inside something. */
    readonly buried: readonly number[]
    /** Cues something over the picture waited on, never given. */
    readonly uncued: readonly string[]
}

/** What a shot's setup and action are given. */
export type ShotContext = {
    /** Its creatures, by the names it gave them. */
    readonly cast: Readonly<Record<string, Body>>
    readonly set: { readonly world: World; readonly origin: Vec3; point(name: string): Vec3; at(spot: Spot): Vec3 }
    /** s of the shot's own time. */
    wait(seconds: number): Promise<void>
    /** What's over the picture waits on this. */
    cue(name: string): void
}

type Waiting = { readonly player: string; readonly id: string; readonly rolling: () => void; readonly done: (report: string) => void }

// the hour a shot's filmed at that says none: one, so filmed again it's lit the same
const UNSAID = [9, 9] as const

/**
 * Stage — shots played through a player's camera (sprint 207): its cast hatched, its setup run, its places
 * worked out in the world, and the whole sent to their client, which flies it; then its action, as it rolls.
 * A cutscene plays so (`player.camera.play`), and terra film films so.
 */
export function Stage(opts: { channel: ChannelT; after: (seconds: number, fn: () => void) => () => void }) {
    let shots = 0
    let waiting: Waiting[] = []

    async function shoot(o: { player: Player; film: FilmDef; shot: string; set: SetT; take?: Take }): Promise<Report> {
        const shot = o.film.shots[o.shot]
        if (!shot) throw err("FILM_INVALID", { detail: `${o.film.name} has no shot ${JSON.stringify(o.shot)}: ${Object.keys(o.film.shots).join(", ")}` })
        const id = `${o.film.name}/${o.shot}#${++shots}`
        const cues = new Set<string>()
        const timers: (() => void)[] = []
        const cast: Record<string, Body> = {}
        const places = Places({ set: o.set, cast: cast, at: `${o.film.name}/${o.shot}` })
        const context: ShotContext = Object.freeze({
            cast: cast,
            set: Object.freeze({ world: o.set.world, origin: o.set.origin, point: places.point, at: (s: Spot) => places.world(s, false) }),
            wait: (s: number) => new Promise<void>(resolve => { timers.push(opts.after(s, resolve)) }),
            cue(name: string) {
                cues.add(String(name))
                opts.channel.tell(Call["camera.cue"], o.player.name, String(name))
            },
        })
        try {
            for (const [who, c] of Object.entries(shot.cast)) {
                const at = places.world(c.at, typeof apart(c.at).at !== "string")
                await o.set.world.load({ min: [Math.floor(at[0]) - 2, Math.floor(at[1]) - 2, Math.floor(at[2]) - 2], max: [Math.floor(at[0]) + 2, Math.floor(at[1]) + 3, Math.floor(at[2]) + 2] })
                await opts.channel.ready()
                const body = o.set.world.bodies.spawn(c.species, at, { genes: c.genes, seed: Bun.hash.crc32(`${o.film.name}/${who}`) })
                body.hold()
                cast[who] = body
            }
            await shot.setup?.(context)
            await opts.channel.ready()
            let failed: unknown = null
            const played = new Promise<string>(resolve => {
                const roll = () => {
                    for (const [who, c] of Object.entries(shot.cast)) if (!c.still) cast[who]?.free()
                    // (its failure ends the wait; what it does up to its first wait is done before the first frame)
                    if (shot.action) Promise.resolve().then(() => shot.action?.(context)).catch((e: unknown) => {
                        failed = e
                        opts.channel.tell(Call["camera.stop"], o.player.name)
                    })
                    if (o.take) setImmediate(() => opts.channel.tell(Call["camera.action"], o.player.name))
                }
                waiting.push({ player: o.player.name, id: id, rolling: roll, done: resolve })
                opts.channel.ask(Call["camera.play"], o.player.name, JSON.stringify(order({ id: id, film: o.film, shot: shot, places: places, take: o.take })))
                if (!o.take) roll()
            })
            const said: unknown = JSON.parse(await played)
            if (failed) throw failed
            const { skipped, late, buried } = said as { skipped: boolean; late: number; buried: number[] }
            const uncued = shot.over.flatMap(v => typeof v.at === "string" && !cues.has(v.at) ? [v.at] : [])
            return { skipped: skipped, late: late, buried: buried, uncued: uncued }
        } finally {
            waiting = waiting.filter(w => w.id !== id)
            for (const stop of timers) stop()
            await opts.channel.ready()
            for (const body of Object.values(cast)) if (body.alive) body.remove()
        }
    }

    /** The shot as the client reads it (client/app/film/order.cpp). */
    function order(o: { id: string; film: FilmDef; shot: ShotDef; places: PlacesT; take?: Take }): object {
        const t = o.shot.camera
        const [places, placesBody] = o.places.list(t.places, t.ground)
        const [looks, looksBody] = o.places.list(t.looks, t.ground)
        const all = o.film.set.hour
        const hour = o.shot.hour ?? (all === null ? null : [all, all] as const)
        return {
            id: o.id,
            track: { seconds: o.shot.seconds, places: places, looks: looks, placesBody: placesBody, looksBody: looksBody, ease: t.ease, lens: t.lens, roll: t.roll, shake: t.shake, seed: 1, lag: t.lag, aperture: t.aperture, focus: t.focus },
            days: hour ? days(o.places.origin, hour) : o.take ? days(o.places.origin, UNSAID, true) : null,
            over: o.shot.over.map(v => ({ piece: v.piece, props: v.props, ...(typeof v.at === "string" ? { cue: v.at } : { at: v.at }), for: v.for, pin: pin(v, o.places) })),
            take: o.take ?? null,
        }
    }

    /** The sky's days between two hours there. `any`: nobody asked for them, so where there's none the sky's as it is. */
    function days(at: Vec3, hour: readonly [number, number], any = false): [number, number] | null {
        const answer = opts.channel.ask(Call["camera.day"], at[0], at[1], at[2], hour[0])
        if (!Array.isArray(answer) && any) return null
        if (!Array.isArray(answer)) throw err("FILM_INVALID", { detail: `there's no hour ${hour[0]} at ${at.join(", ")}: its sun never moves` })
        const [day, each] = answer as [number, number]
        return [day, day + (hour[1] - hour[0]) * Math.abs(each)]
    }

    return {
        shoot: shoot,
        /** Their camera theirs again. */
        stop: (player: string) => opts.channel.tell(Call["camera.stop"], player),
        step(happened: readonly Happening[]): void {
            for (const h of happened) {
                if (h.kind === "cameraRolling") waiting.find(w => w.player === h.player && w.id === h.shot)?.rolling()
                else if (h.kind === "cameraDone") waiting.find(w => w.player === h.player && w.id === h.shot)?.done(h.report)
                else if (h.kind === "leave") for (const w of waiting.filter(w => w.player === h.player)) w.done(`{"skipped":true,"late":0,"buried":[]}`)
            }
        },
    }
}

export type StageT = ReturnType<typeof Stage>
type PlacesT = ReturnType<typeof Places>

function pin(v: OverDef, places: PlacesT): object | null {
    if (v.pin === null) return null
    const [[at], body] = places.list([v.pin], false)
    return { body: body, at: at }
}

/** A shot's spots, worked out in its set. */
function Places(opts: { set: SetT; cast: Readonly<Record<string, Body>>; at: string }) {
    const { origin, scene, world: on } = opts.set

    function point(name: string): Vec3 {
        if (!scene) throw err("FILM_INVALID", { detail: `${opts.at}: ${JSON.stringify(name)} is none of its cast, and its set has no scene to have a point of that name` })
        return scene.point(name)
    }

    /** Where a spot is in the world; `ground`, its height over the land there. */
    function world(s: Spot, ground: boolean): Vec3 {
        const { at, off } = apart(s)
        if (typeof at === "string") {
            const from = opts.cast[at]?.position ?? point(at)
            return [from[0] + off[0], from[1] + off[1], from[2] + off[2]]
        }
        const [x, z] = [origin[0] + at[0] + off[0], origin[2] + at[2] + off[2]]
        return [x, (ground ? on.ground(Math.round(x), Math.round(z)) : origin[1]) + at[1] + off[1], z]
    }

    /** A list of them, from one of the cast (its id) or in the world (0): never some of each. */
    function list(spots: readonly Spot[], ground: boolean): [Vec3[], number] {
        const whose = spots.map(s => apart(s).at).map(at => typeof at === "string" ? opts.cast[at] : undefined)
        const body = whose[0]
        if (whose.some(w => w !== body)) throw err("FILM_INVALID", { detail: `${opts.at}: its places are all from one of the cast, or none are` })
        return body ? [spots.map(s => [...apart(s).off] as Vec3), body.id] : [spots.map(s => world(s, ground)), 0]
    }

    return { origin: origin, point: point, world: world, list: list }
}
