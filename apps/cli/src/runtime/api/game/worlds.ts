import type { Body as BodyHandle } from "./bodies"
import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { RunningT } from "../../running"
import { Store, type Store as StoreT } from "../store"
import type { Disposer, HandlersT } from "../handlers"
import type { WantsT } from "../wants"
import type { Happening } from "../../channel"
import { Event } from "../../wire"
import { Blocks, type Setting } from "./blocks"
import type { Node } from "../shape"
import { Guards } from "./guards"
import { Bodies, type BodiesT } from "./bodies"
import { Prompts } from "./prompts"
import { WorldScenes, type SceneDecl, type SceneLib } from "./scene"
import { Matter } from "./matter"
import type { Substance } from "../content/substances"
import type { Player } from "./players"

export type Vec3 = readonly [number, number, number]
export type Season = "spring" | "summer" | "autumn" | "winter"
export type Moment = "dawn" | "noon" | "dusk" | "midnight"

/** A place's time on its world, as it was when read. */
export type CalendarReading = {
    readonly year: number
    readonly day: number
    readonly hour: number
    readonly season: Season
    readonly daylight: number
    readonly dayLength: number | null
    until(when: Moment | number): number | null
}

export type Area = { readonly min: Vec3; readonly max: Vec3 }

/** A block placed or broken: after the fact, so it can't be refused (a guard can). */
export type BlockEvent = { readonly world: World; readonly pos: Vec3; readonly block: string; readonly player: unknown }
type BlockEventName = "placed" | "broken"

export type World = {
    readonly name: string
    readonly calendar: { at(pos: Vec3): CalendarReading }
    readonly spawn: Vec3
    readonly store: StoreT
    ground(x: number, z: number): number
    near(latitude: number, longitude: number): Vec3
    get(pos: Vec3): string
    set(pos: Vec3, block: string, e?: Setting): void
    fill(area: Area, block: string, e?: Setting): void
    lay(shape: unknown, at: Vec3, e?: { block?: string }): void
    replace(area: Area, from: string, to: string): void
    find(area: Area, block: string): readonly Vec3[]
    load(area: Area): Promise<void>
    guard(area: Area, rule: unknown): Disposer
    on(event: BlockEventName, fn: (e: BlockEvent) => unknown): Disposer
    readonly scenes: ReturnType<typeof WorldScenes>
    readonly bodies: ReturnType<BodiesT["of"]>
}

const SEASONS: readonly string[] = ["spring", "summer", "autumn", "winter"]

/**
 * Worlds — the planets as mods hold them, by name (`game.worlds`): each one's calendar, spawn,
 * ground, store and blocks, and what's placed and broken on it. Matter and bodies say so when
 * they're touched: they aren't wired yet.
 */
export function Worlds(opts: { channel: ChannelT; running: RunningT; handlers: HandlersT; wants: WantsT; sound: (name: unknown) => string; substance: (id: unknown) => Substance; scene: (name: string) => SceneDecl; lib: SceneLib; shape: (v: unknown, at: string) => Node }) {
    const held = new Map<string, World>()
    const guards = Guards({ channel: opts.channel })
    const blocks = Blocks({ channel: opts.channel, guards: guards, shape: opts.shape })
    const bodies = Bodies({ channel: opts.channel, handlers: opts.handlers, wants: opts.wants })
    let wild: boolean | null = null // what a mod said of wild creatures, till it's told
    function tellWild(): void {
        if (wild === null) return
        opts.channel.ask(Call["bodies.wild"], wild ? 1 : 0)
        wild = null
    }
    const prompts = Prompts({ channel: opts.channel, running: opts.running, wants: opts.wants })
    const matter = Matter({ channel: opts.channel, sound: opts.sound, substance: opts.substance })
    // handlers on every world (game.worlds.on), and on one (world.on), by event
    const everywhere = { placed: opts.handlers.set<[BlockEvent]>(), broken: opts.handlers.set<[BlockEvent]>() }
    const onWorld = new Map<string, typeof everywhere>()

    function on(world: string | null, event: unknown, fn: (e: BlockEvent) => unknown): Disposer {
        checks.function(fn, `the ${String(event)} handler`)
        if (event !== "placed" && event !== "broken") {
            if (event === "used" || event === "arrived" || event === "left") return checks.unwired(`the world's ${event} event`)
            throw err("ARGUMENT_INVALID", { detail: `a world has no event ${JSON.stringify(event)}` })
        }
        let sets = everywhere
        if (world !== null) {
            sets = onWorld.get(world) ?? { placed: opts.handlers.set<[BlockEvent]>(), broken: opts.handlers.set<[BlockEvent]>() }
            onWorld.set(world, sets)
        }
        const release = opts.wants.want(Event[event])
        const remove = sets[event].add(fn)
        return () => {
            remove()
            release()
        }
    }

    /** A window: guards told, loads settled, then what was placed and broken handed out. */
    function step(happened: readonly Happening[], playerOf: (name: string) => Player | undefined): void {
        guards.flush()
        tellWild()
        blocks.step()
        bodies.step(happened, playerOf)
        prompts.step(happened, playerOf)
        for (const h of happened) {
            if (h.kind !== "placed" && h.kind !== "broken") continue
            const e: BlockEvent = Object.freeze({ world: of(h.world), pos: h.pos, block: h.block, player: h.player === null ? undefined : playerOf(h.player) })
            everywhere[h.kind].run(e)
            onWorld.get(h.world)?.[h.kind].run(e)
        }
    }

    function list(): readonly World[] {
        const names = opts.channel.ask(Call["worlds.list"])
        if (!Array.isArray(names)) throw err("PROTOCOL", { detail: "worlds.list didn't answer a list" })
        return names.map(n => of(String(n)))
    }

    /** The world a place is on, and its time there, in one call. */
    function where(pos: Vec3): { world: World; reading: CalendarReading } {
        const raw = parse.time(opts.channel.ask(Call["world.time"], pos[0], pos[1], pos[2]))
        if (!raw) throw err("NOT_PLACED", { detail: `${JSON.stringify(pos)} is on no world (a seam, or a world terra didn't make)` })
        return { world: of(raw.body), reading: raw.reading }
    }

    function of(name: string): World {
        const known = held.get(name)
        if (known) return known
        const placing = blocks.of(name)
        const world: World = Object.freeze({
            name: name,
            calendar: Object.freeze({
                at(pos: Vec3): CalendarReading {
                    const here = where(checks.vec3(pos))
                    if (here.world !== world) throw err("WRONG_WORLD", { detail: `${JSON.stringify(pos)} is on ${here.world.name}, not ${name}` })
                    return here.reading
                },
            }),
            get planet() { return checks.unwired("world.planet") },
            get players() { return checks.unwired("world.players") },
            store: Store({ channel: opts.channel, scope: `world:${name}`, owner: opts.running.current }),
            get spawn(): Vec3 {
                const at = parse.at(opts.channel.ask(Call["world.spawn"], name), "world.spawn")
                if (!at) throw err("NOT_PLACED", { detail: `${name} has no land to spawn on` })
                return at
            },
            near(latitude: number, longitude: number): Vec3 {
                if (![latitude, longitude].every(Number.isFinite)) throw err("ARGUMENT_INVALID", { detail: "near takes a latitude and a longitude, in degrees" })
                const at = opts.channel.ask(Call["world.near"], name, latitude, longitude)
                if (at === null || at === undefined) throw err("NOT_PLACED", { detail: `${name} has no land near latitude ${latitude}, longitude ${longitude}` })
                return checks.vec3(at)
            },
            ground(x: number, z: number): number {
                const [cx, , cz] = checks.vec3([x, 0, z])
                const y = opts.channel.ask(Call["world.ground"], name, cx, cz)
                if (y === null || y === undefined) throw err("WRONG_WORLD", { detail: `[${cx}, ${cz}] isn't a column of ${name} (a seam, or another world's)` })
                if (typeof y !== "number" || !Number.isFinite(y)) throw err("PROTOCOL", { detail: "world.ground didn't answer a height" })
                return y
            },
            ...matter.of(name),
            effects: Object.freeze({
                play(effect: unknown, at: unknown, e?: { dir?: unknown; on?: BodyHandle }) {
                    if (typeof effect !== "string") throw err("ARGUMENT_INVALID", { detail: "an effect is named: \"<prefix>:<name>\" (content.effects)" })
                    const pos = checks.vec3(at)
                    const dir = e?.dir === undefined ? [0, 1, 0] : checks.vec3(e.dir)
                    const body = e?.on?.id ?? 0
                    const id = opts.channel.ask(Call["effect.play"], name, effect, pos[0], pos[1], pos[2], dir[0], dir[1], dir[2], body)
                    if (typeof id !== "number") throw err("PROTOCOL", { detail: "effect.play didn't answer an id" })
                    let playing = true
                    return Object.freeze({
                        stop(): void {
                            if (!playing) return
                            playing = false
                            opts.channel.ask(Call["effect.stop"], id)
                        },
                    })
                },
            }),
            bodies: bodies.of(name),
            prompt: prompts.of(name),
            ...placing,
            scenes: WorldScenes({ world: placing, scenes: opts.scene, lib: opts.lib }),
            on: (event: unknown, fn: (e: BlockEvent) => unknown) => on(name, event, fn),
            regenerate: () => checks.unwired("world.regenerate"),
            keep: () => checks.unwired("world.keep"),
            drop: () => checks.unwired("world.drop"),
            climate: () => checks.unwired("world.climate"),
        })
        held.set(name, world)
        return world
    }

    const api = Object.freeze({
        get(name: unknown): World {
            if (typeof name !== "string") throw err("ARGUMENT_INVALID", { detail: "a world is named by a string" })
            const world = list().find(w => w.name === name)
            if (!world) throw err("WORLD_UNKNOWN", { detail: `there's no world ${name}` })
            return world
        },
        list: list,
        on: (event: unknown, fn: (e: BlockEvent) => unknown) => on(null, event, fn),
        instance: () => checks.unwired("game.worlds.instance"),
        wild: (on: unknown) => {
            if (typeof on !== "boolean") throw err("ARGUMENT_INVALID", { detail: "wild takes true or false" })
            // (said at load, as it's meant to be: told at the first window)
            wild = on
            if (opts.channel.inWindow()) tellWild()
        },
    })

    return { api: api, where: where, step: step, bodyOf: bodies.known }
}

export type WorldsT = ReturnType<typeof Worlds>

const parse = {
    /** [x, y, z], or nil. */
    at(answer: unknown, call: string): Vec3 | null {
        if (answer === null || answer === undefined) return null
        const [x, y, z] = Array.isArray(answer) && answer.length === 3 ? answer : []
        if (typeof x !== "number" || typeof y !== "number" || typeof z !== "number") throw err("PROTOCOL", { detail: `${call} didn't answer [x, y, z]` })
        return Object.freeze([x, y, z] as const)
    },
    /** [body, year, day, hour, daylight, season, day seconds], or nil: off every world. */
    time(answer: unknown): { body: string; reading: CalendarReading } | null {
        if (answer === null || answer === undefined) return null
        if (!Array.isArray(answer) || answer.length !== 7) throw err("PROTOCOL", { detail: "world.time didn't answer a reading" })
        const [body, year, day, hour, daylight, season, seconds] = answer as unknown[]
        if (typeof body !== "string" || typeof season !== "string" || !SEASONS.includes(season)
            || ![year, day, hour, daylight, seconds].every(n => typeof n === "number" && Number.isFinite(n)))
            throw err("PROTOCOL", { detail: `world.time answered ${JSON.stringify(answer)}` })
        return {
            body: body,
            reading: Reading({
                year: year as number, day: day as number, hour: hour as number, daylight: daylight as number,
                season: season as Season, dayLength: (seconds as number) > 0 ? seconds as number : null,
            }),
        }
    },
}

/** One reading, and when a moment of its day next comes: worked out here, from the sun's day. */
function Reading(r: Omit<CalendarReading, "until">): CalendarReading {
    // the sun's up for `daylight` of the day, either side of noon
    const MOMENTS: Record<Moment, number | null> = {
        midnight: 0,
        noon: 12,
        dawn: r.daylight > 0 && r.daylight < 1 ? 12 * (1 - r.daylight) : null,
        dusk: r.daylight > 0 && r.daylight < 1 ? 12 * (1 + r.daylight) : null,
    }

    function until(when: Moment | number): number | null {
        let hour: number | null
        if (typeof when === "number") {
            if (!Number.isFinite(when) || when < 0 || when >= 24) throw err("ARGUMENT_INVALID", { detail: `an hour is 0 to 24, not ${when}` })
            hour = when
        } else {
            if (!(when in MOMENTS)) throw err("ARGUMENT_INVALID", { detail: `the moments are dawn, noon, dusk and midnight, not ${JSON.stringify(when)}` })
            hour = MOMENTS[when]
        }
        if (hour === null || r.dayLength === null) return null
        // the next one: now counts as a day away
        let hours = ((hour - r.hour) % 24 + 24) % 24
        if (hours < 1e-6) hours = 24
        return hours / 24 * r.dayLength
    }

    return Object.freeze({ ...r, until: until })
}
