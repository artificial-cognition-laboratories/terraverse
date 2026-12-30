import { err } from "../../../errors"
import type { CallCode, ChannelT, Step } from "../../channel"
import { Call, Event } from "../../wire"
import type { WantsT } from "../wants"
import type { Body } from "./bodies"
import { PlayerUi, type Pieces } from "./ui"
import type { PanelsT } from "./panels"
import type { RunningT } from "../../running"
import { checks } from "../checks"
import { Refused } from "../refused"
import { WEAR_SLOTS, type WearSlot } from "../content/worn"
import type { Disposer, HandlersT } from "../handlers"
import type { Vec3, World, WorldsT } from "./worlds"
import { PlayerCamera, type PlayerCameraT } from "./camera"
import type { FilmDef, StageT } from "../film"

export type Player = {
    readonly name: string
    readonly connected: boolean
    readonly position: Vec3
    readonly world: World
    place(pos: Vec3, world?: World): void
    tell(message: string): void
    can(permission: string): boolean
    kick(reason: string): void
    readonly hp: number
    readonly hpMax: number
    /** A negative amount heals. `by`: the player it's counted to. */
    hurt(amount: number, e?: { by?: Player }): void
    heal(amount: number): void
    /** Up again at full health, where they are. */
    revive(): void
    /** → how many didn't fit. */
    give(item: string, count?: number): number
    /** → how many were taken: at most what they had. */
    take(item: string, count?: number): number
    count(item: string): number
    /** What's in their hand: null for nothing. */
    readonly held: { readonly item: string; readonly count: number } | null
    /** What your mod shows them. */
    readonly ui: ReturnType<typeof PlayerUi>
    /** Their camera, taken for a shot (sprint 207). */
    readonly camera: PlayerCameraT
    /** The spells they may cast (sprint 195). */
    readonly spells: {
        /** `item`'s spell refused them, `reason` shown when they try: mana spent, a silence. */
        lock(item: string, reason: string): void
        unlock(item: string): void
    }
}

/** What players.on hears: who came and went, and their health. */
type PlayersHeard = { join: Player; leave: Player; hurt: PlayerEvents["hurt"]; died: PlayerEvents["died"]; cast: PlayerEvents["cast"]; wear: PlayerEvents["wear"]; drink: PlayerEvents["drink"] }
type Adders = { [K in keyof PlayersHeard]: (fn: (e: PlayersHeard[K]) => unknown) => Disposer }

/** What's heard of players' health. */
export type PlayerEvents = {
    hurt: { readonly player: Player; readonly hp: number; readonly damage: number; readonly by?: Player; readonly body?: Body; readonly part?: "head" | "body" | "legs" }
    died: { readonly player: Player; readonly by?: Player; readonly body?: Body }
    cast: { readonly player: Player; readonly item: string }
    /** One drunk from their hand, gone. */
    drink: { readonly player: Player; readonly item: string }
    /** What they wear changed: all of it, by slot. */
    wear: { readonly player: Player; readonly worn: Readonly<Record<WearSlot, string | null>> }
}
const wornOf = (names: readonly string[]) => Object.freeze(Object.fromEntries(WEAR_SLOTS.map((s, i) => [s, names[i] || null]))) as PlayerEvents["wear"]["worn"]

/** Players — who's in the game: the `game.players` global, kept by each window's joins and leaves. */
export function Players(opts: { channel: ChannelT; handlers: HandlersT; worlds: WorldsT; wants: WantsT; running: RunningT; pieces: Pieces; panels: PanelsT; track: (name: unknown) => string; stage: StageT; film: (name: string) => FilmDef }) {
    const present = new Map<string, PlayerHandle>()
    const joins = opts.handlers.set<[Player]>()
    const leaves = opts.handlers.set<[Player]>()
    const hurts = opts.handlers.set<[PlayerEvents["hurt"]]>()
    const deaths = opts.handlers.set<[PlayerEvents["died"]]>()
    const casts = opts.handlers.set<[PlayerEvents["cast"]]>()
    const wears = opts.handlers.set<[PlayerEvents["wear"]]>()
    const drinks = opts.handlers.set<[PlayerEvents["drink"]]>()

    /** A handler kept while the engine's asked to send its event. */
    function wanted(event: (typeof Event)["playerHurt" | "playerDied" | "spellCast" | "playerWore" | "playerDrank"], remove: Disposer): Disposer {
        const release = opts.wants.want(event)
        return () => {
            remove()
            release()
        }
    }
    let seeded = false

    // each event's handler added to its own set, typed as its event; an unknown event refused
    const adders: Adders = {
        join: fn => joins.add(fn),
        leave: fn => leaves.add(fn),
        hurt: fn => wanted(Event.playerHurt, hurts.add(fn)),
        died: fn => wanted(Event.playerDied, deaths.add(fn)),
        cast: fn => wanted(Event.spellCast, casts.add(fn)),
        wear: fn => wanted(Event.playerWore, wears.add(fn)),
        drink: fn => wanted(Event.playerDrank, drinks.add(fn)),
    }
    function on<E extends keyof PlayersHeard>(event: E, fn: (e: PlayersHeard[E]) => unknown): Disposer {
        checks.function(fn, "players.on's handler")
        if (!Object.hasOwn(adders, event)) throw err("ARGUMENT_INVALID", { detail: `players.on has no event ${JSON.stringify(event)}` })
        const add: Adders[E] = adders[event]
        return add(fn)
    }

    let respawning: [number, string] | null = null // what a mod said of the dead, till it's told
    function tellRespawning(): void {
        if (!respawning) return
        opts.channel.ask(Call["players.respawning"], ...respawning)
        respawning = null
    }
    const api = Object.freeze({
        on: on,
        list: (): readonly Player[] => [...present.values()].map(p => p.player),
        get: (name: string): Player | undefined => present.get(name)?.player,
        respawning: (on: unknown, reason?: unknown) => {
            if (typeof on !== "boolean") throw err("ARGUMENT_INVALID", { detail: "respawning takes true or false" })
            if (!on && (typeof reason !== "string" || reason.trim() === ""))
                throw err("ARGUMENT_INVALID", { detail: "holding the dead says why: it's on their death screen" })
            // (said at load, as it's meant to be: told at the first window)
            respawning = [on ? 1 : 0, on ? "" : String(reason)]
            if (opts.channel.inWindow()) tellRespawning()
        },
    })

    function step(step: Step): void {
        tellRespawning()
        // A sidecar started, or restarted, under a running universe: whoever's here is
        // here, without a join. Handlers greet arrivals, not a reload.
        if (!seeded) {
            seeded = true
            const names = opts.channel.ask(Call["players.list"])
            if (!Array.isArray(names)) throw err("PROTOCOL", { detail: "players.list didn't answer a list" })
            for (const name of names) present.set(String(name), PlayerOf({ name: String(name), channel: opts.channel, worlds: opts.worlds, running: opts.running, pieces: opts.pieces, panels: opts.panels, track: opts.track, stage: opts.stage, film: opts.film }))
        }
        for (const happening of step.happened) {
            if (happening.kind === "join") {
                const handle = present.get(happening.player) ?? PlayerOf({ name: happening.player, channel: opts.channel, worlds: opts.worlds, running: opts.running, pieces: opts.pieces, panels: opts.panels, track: opts.track, stage: opts.stage, film: opts.film })
                present.set(happening.player, handle)
                joins.run(handle.player)
            } else if (happening.kind === "leave") {
                const handle = present.get(happening.player)
                if (!handle) continue
                present.delete(happening.player)
                handle.left()
                leaves.run(handle.player)
            } else if (happening.kind === "playerHurt") {
                const who = present.get(happening.player)
                if (!who) continue
                hurts.run(Object.freeze({
                    player: who.player, hp: happening.hp, damage: happening.damage,
                    by: happening.by === null ? undefined : present.get(happening.by)?.player,
                    body: happening.body === 0 ? undefined : opts.worlds.bodyOf(happening.body),
                    part: happening.part ?? undefined,
                }))
            } else if (happening.kind === "spellCast") {
                const who = present.get(happening.player)
                if (who) casts.run(Object.freeze({ player: who.player, item: happening.item }))
            } else if (happening.kind === "playerDrank") {
                const who = present.get(happening.player)
                if (who) drinks.run(Object.freeze({ player: who.player, item: happening.item }))
            } else if (happening.kind === "playerWore") {
                const who = present.get(happening.player)
                if (who) wears.run(Object.freeze({ player: who.player, worn: wornOf(happening.worn) }))
            } else if (happening.kind === "playerDied") {
                const who = present.get(happening.player)
                if (!who) continue
                deaths.run(Object.freeze({
                    player: who.player,
                    by: happening.by === null ? undefined : present.get(happening.by)?.player,
                    body: happening.body === 0 ? undefined : opts.worlds.bodyOf(happening.body),
                }))
            }
        }
    }

    return { api: api, step: step }
}

export type PlayersT = ReturnType<typeof Players>
type PlayerHandle = ReturnType<typeof PlayerOf>

/** One player, as mods hold them: still there to read after they've left, and saying so. */
function PlayerOf(opts: { name: string; channel: ChannelT; worlds: WorldsT; running: RunningT; pieces: Pieces; panels: PanelsT; track: (name: unknown) => string; stage: StageT; film: (name: string) => FilmDef }) {
    let connected = true

    function here(): void {
        if (!connected) throw err("PLAYER_GONE", { detail: `${opts.name} has left` })
    }

    const ui = PlayerUi({ name: opts.name, channel: opts.channel, running: opts.running, pieces: opts.pieces, panels: opts.panels, track: opts.track, here: here })

    function locked(item: string, reason: string): void {
        here()
        opts.channel.ask(Call["magic.lock"], opts.name, checks.block(item), reason)
    }
    const spells = Object.freeze({
        lock(item: string, reason: unknown) {
            if (typeof reason !== "string" || reason.trim() === "") throw err("ARGUMENT_INVALID", { detail: "a lock says why: it's shown to them" })
            locked(item, reason)
        },
        unlock: (item: string) => locked(item, ""),
    })

    const ELEMENTS = ["physical", "cold", "fire", "storm"] as const
    const stats = Object.freeze({
        set(s: unknown) {
            here()
            if (typeof s !== "object" || s === null) throw err("ARGUMENT_INVALID", { detail: "stats are an object: { life, speed, dealt, taken, crit }" })
            const num = (v: unknown, field: string, otherwise: number) => {
                if (v === undefined) return otherwise
                if (typeof v !== "number" || !Number.isFinite(v)) throw err("ARGUMENT_INVALID", { detail: `stats.${field} is a number` })
                return v
            }
            const by = (v: unknown, field: string) => {
                if (v !== undefined && (typeof v !== "object" || v === null)) throw err("ARGUMENT_INVALID", { detail: `stats.${field} is { physical?, cold?, fire?, storm? }` })
                return ELEMENTS.map(e => num(v === undefined ? undefined : Reflect.get(v, e), `${field}.${e}`, 1))
            }
            const life = num(Reflect.get(s, "life"), "life", 20)
            const speed = num(Reflect.get(s, "speed"), "speed", 1)
            const crit: unknown = Reflect.get(s, "crit")
            if (crit !== undefined && (typeof crit !== "object" || crit === null)) throw err("ARGUMENT_INVALID", { detail: "stats.crit is { chance?, harm? }" })
            const at = (field: string) => (crit === undefined ? undefined : Reflect.get(crit, field))
            opts.channel.ask(Call["player.stats"], opts.name, life, speed, ...by(Reflect.get(s, "dealt"), "dealt"), ...by(Reflect.get(s, "taken"), "taken"), num(at("chance"), "crit.chance", 0), num(at("harm"), "crit.harm", 0))
        },
    })

    const player: Player = Object.freeze({
        name: opts.name,
        ui: ui,
        spells: spells,
        camera: PlayerCamera({ player: () => player, stage: opts.stage, film: opts.film }),
        stats: stats,
        worn() {
            here()
            const names = opts.channel.ask(Call["player.worn"], opts.name)
            if (!Array.isArray(names) || names.length !== WEAR_SLOTS.length) throw err("PROTOCOL", { detail: "player.worn didn't answer every slot" })
            return wornOf(names.map(String))
        },
        get connected() { return connected },
        get position(): Vec3 {
            here()
            const at = opts.channel.ask(Call["player.position"], opts.name)
            if (at === null || at === undefined) throw err("NOT_PLACED", { detail: `${opts.name} isn't in the world yet` })
            const [x, y, z] = Array.isArray(at) && at.length === 3 ? at : []
            if (typeof x !== "number" || typeof y !== "number" || typeof z !== "number")
                throw err("PROTOCOL", { detail: "player.position didn't answer [x, y, z]" })
            return Object.freeze([x, y, z] as const)
        },
        get world(): World {
            return opts.worlds.where(player.position).world
        },
        place(pos: Vec3, world?: World) {
            here()
            const to = checks.vec3(pos)
            const there = opts.worlds.where(to).world
            if (world !== undefined && world !== there)
                throw err("WRONG_WORLD", { detail: `${JSON.stringify(to)} is on ${there.name}, not ${world.name}` })
            const why = opts.channel.ask(Call["player.place"], opts.name, to[0], to[1], to[2])
            if (typeof why !== "string") throw err("PROTOCOL", { detail: "player.place didn't answer" })
            if (why !== "") throw new Refused(why)
        },
        tell(message: string) {
            here()
            opts.channel.tell(Call["player.tell"], opts.name, String(message))
        },
        can(permission: string) {
            here()
            checks.permission(permission)
            const may = opts.channel.ask(Call["player.can"], opts.name, permission)
            if (typeof may !== "boolean") throw err("PROTOCOL", { detail: "player.can didn't answer yes or no" })
            return may
        },
        kick(reason: string) {
            here()
            if (typeof reason !== "string" || reason.trim() === "") throw err("ARGUMENT_INVALID", { detail: "a kick says why" })
            opts.channel.tell(Call["player.kick"], opts.name, reason)
        },
        get hp() { return health()[0] },
        get hpMax() { return health()[1] },
        hurt(amount: number, e?: { by?: Player }) {
            here()
            opts.channel.ask(Call["player.hurt"], opts.name, finite(amount), e?.by?.name ?? "")
        },
        heal(amount: number) {
            player.hurt(-finite(amount))
        },
        revive() {
            here()
            opts.channel.ask(Call["player.revive"], opts.name)
        },
        give: (item: string, count = 1) => counted(Call["player.give"], item, count),
        take: (item: string, count = 1) => counted(Call["player.take"], item, count),
        count(item: string) {
            here()
            const n = opts.channel.ask(Call["player.count"], opts.name, checks.block(item))
            if (typeof n !== "number") throw err("PROTOCOL", { detail: "player.count didn't answer a number" })
            return n
        },
        get held() {
            here()
            const r = opts.channel.ask(Call["player.held"], opts.name)
            if (!Array.isArray(r) || typeof r[0] !== "string" || typeof r[1] !== "number") throw err("PROTOCOL", { detail: "player.held didn't answer" })
            return r[0] === "" ? null : Object.freeze({ item: r[0], count: r[1] })
        },
    })

    function health(): [number, number] {
        here()
        const r = opts.channel.ask(Call["player.health"], opts.name)
        if (!Array.isArray(r) || typeof r[0] !== "number" || typeof r[1] !== "number") throw err("PROTOCOL", { detail: "player.health didn't answer" })
        return [r[0], r[1]]
    }

    function finite(n: unknown): number {
        if (typeof n !== "number" || !Number.isFinite(n)) throw err("ARGUMENT_INVALID", { detail: "an amount is a number" })
        return n
    }

    function counted(call: CallCode, item: string, count: unknown): number {
        here()
        if (!Number.isInteger(count) || (count as number) < 1) throw err("ARGUMENT_INVALID", { detail: "a count is a whole number, at least 1" })
        const n = opts.channel.ask(call, opts.name, checks.block(item), count)
        if (typeof n !== "number") throw err("PROTOCOL", { detail: "the engine didn't answer a count" })
        return n
    }

    return { player: player, left: () => { connected = false } }
}
