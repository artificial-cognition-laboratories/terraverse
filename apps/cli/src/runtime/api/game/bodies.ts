import { err } from "../../../errors"
import type { ChannelT, Happening } from "../../channel"
import { Call, Event } from "../../wire"
import { checks } from "../checks"
import type { Disposer, HandlersT } from "../handlers"
import type { WantsT } from "../wants"

type Vec3 = readonly [number, number, number]

/** What's heard of a body. */
export type BodyEvents = {
    hurt: { readonly body: Body; readonly hp: number; readonly damage: number; readonly player?: unknown; readonly part?: "head" | "body" | "legs" }
    died: { readonly body: Body; readonly player?: unknown }
    broke: { readonly body: Body; readonly pos: Vec3; readonly block: string }
}
type BodyEventName = keyof BodyEvents
type Adders = { [K in BodyEventName]: (fn: (e: BodyEvents[K]) => unknown) => Disposer }

/** How a body goes after something, or somewhere: striking what's in its way, and how fast, of its top speed. */
export type BodyGoal = { breaks?: boolean; pace?: number }
const PACE = 0.9

export type Body = {
    readonly id: number
    readonly world: string
    readonly species: string
    readonly alive: boolean
    readonly position: Vec3
    readonly velocity: Vec3
    readonly hp: number
    readonly hpMax: number
    genes(): Readonly<Record<string, number>>
    chase(player: { readonly name: string }, e?: BodyGoal): void
    go(pos: Vec3, e?: BodyGoal): void
    hold(): void
    free(): void
    hurt(amount: number, e?: { by?: { readonly name: string } }): void
    remove(): void
    on<E extends BodyEventName>(event: E, fn: (e: BodyEvents[E]) => unknown): Disposer
}

const KINDS: Record<BodyEventName, (typeof Event)["bodyHurt" | "bodyDied" | "bodyBroke"]> = { hurt: Event.bodyHurt, died: Event.bodyDied, broke: Event.bodyBroke }

/**
 * Bodies — the creatures mods make and drive (`world.bodies`): spawned of a species, with genes, sent
 * after a player or to a place (the engine paths and walks them there, breaking what's in the way if
 * told to), hurt, and heard of: hurt, dead, a block broken. A Body outlives its creature and says so:
 * `alive` is false, and its verbs throw BODY_GONE.
 */
export function Bodies(opts: { channel: ChannelT; handlers: HandlersT; wants: WantsT }) {
    const held = new Map<number, { body: Body; gone: () => void; sets: ReturnType<typeof setsOf> }>()
    const everywhere = setsOf()

    function setsOf() {
        return { hurt: opts.handlers.set<[BodyEvents["hurt"]]>(), died: opts.handlers.set<[BodyEvents["died"]]>(), broke: opts.handlers.set<[BodyEvents["broke"]]>() }
    }

    /** Each event's handler added to its own set (so each is typed as its event), and the engine asked to send it meanwhile. */
    function onOf(sets: ReturnType<typeof setsOf>): Adders {
        const kept = (event: BodyEventName, remove: Disposer): Disposer => {
            const release = opts.wants.want(KINDS[event])
            return () => {
                remove()
                release()
            }
        }
        return {
            hurt: (fn: (e: BodyEvents["hurt"]) => unknown) => kept("hurt", sets.hurt.add(checks.function(fn, "the hurt handler"))),
            died: (fn: (e: BodyEvents["died"]) => unknown) => kept("died", sets.died.add(checks.function(fn, "the died handler"))),
            broke: (fn: (e: BodyEvents["broke"]) => unknown) => kept("broke", sets.broke.add(checks.function(fn, "the broke handler"))),
        }
    }

    /** `on(event, fn)` over the typed adders: an unknown event is refused. */
    function on(adders: Adders) {
        return <E extends BodyEventName>(event: E, fn: (e: BodyEvents[E]) => unknown): Disposer => {
            if (!Object.hasOwn(adders, event)) throw err("ARGUMENT_INVALID", { detail: `a body has no event ${JSON.stringify(event)}` })
            const add: Adders[E] = adders[event]
            return add(fn)
        }
    }

    function handle(id: number, world: string, species: string): Body {
        const known = held.get(id)
        if (known) return known.body
        let alive = true
        const sets = setsOf()
        const here = () => {
            if (!alive) throw err("BODY_GONE", { detail: `${species} ${id} is gone` })
        }
        const read = () => {
            here()
            const r = opts.channel.ask(Call["body.read"], id)
            if (r === null || r === undefined) {
                alive = false
                throw err("BODY_GONE", { detail: `${species} ${id} is gone` })
            }
            if (!Array.isArray(r) || r.length !== 9) throw err("PROTOCOL", { detail: "body.read didn't answer a body" })
            return r as [string, number, number, number, number, number, number, number, number]
        }
        const goal = (kind: string, player: string, pos: Vec3, e?: BodyGoal) => {
            here()
            const pace = e?.pace ?? PACE
            if (!(typeof pace === "number" && pace > 0 && pace <= 1)) throw err("ARGUMENT_INVALID", { detail: "a body's pace is over 0, and at most 1: its top speed" })
            opts.channel.ask(Call["body.goal"], id, kind, player, ...pos, e?.breaks === true, pace)
        }
        const body: Body = Object.freeze({
            id: id,
            world: world,
            species: species,
            // (asked, not remembered: a body the engine let go reads as gone now, not at its next verb)
            get alive() {
                if (alive && opts.channel.ask(Call["body.read"], id) == null) alive = false
                return alive
            },
            get position(): Vec3 {
                const r = read()
                return Object.freeze([r[1], r[2], r[3]] as const)
            },
            get velocity(): Vec3 {
                const r = read()
                return Object.freeze([r[4], r[5], r[6]] as const)
            },
            get hp() { return read()[7] },
            get hpMax() { return read()[8] },
            genes() {
                here()
                const json = opts.channel.ask(Call["body.genes"], id)
                if (typeof json !== "string") throw err("BODY_GONE", { detail: `${species} ${id} is gone` })
                return Object.freeze(JSON.parse(json) as Record<string, number>)
            },
            chase(player: { readonly name: string }, e?: BodyGoal) {
                if (typeof player?.name !== "string") throw err("ARGUMENT_INVALID", { detail: "chase a Player" })
                goal("chase", player.name, [0, 0, 0], e)
            },
            go(pos: Vec3, e?: BodyGoal) {
                goal("go", "", checks.vec3(pos), e)
            },
            hold: () => goal("hold", "", [0, 0, 0]),
            free: () => goal("free", "", [0, 0, 0]),
            hurt(amount: number, e?: { by?: { readonly name: string } }) {
                here()
                if (typeof amount !== "number" || !Number.isFinite(amount)) throw err("ARGUMENT_INVALID", { detail: "hurt by a number" })
                opts.channel.ask(Call["body.hurt"], id, amount, e?.by?.name ?? "")
            },
            remove() {
                if (!alive) return
                opts.channel.tell(Call["body.remove"], id)
                gone()
            },
            on: on(onOf(sets)),
        })
        const gone = () => {
            alive = false
            held.delete(id)
        }
        held.set(id, { body: body, gone: gone, sets: sets })
        return body
    }

    const everywhereOn = on(onOf(everywhere))

    function of(world: string) {
        return Object.freeze({
            spawn(species: unknown, pos: unknown, e?: { genes?: Record<string, number>; hp?: number; seed?: number }): Body {
                const name = checks.block(species)
                const p = checks.vec3(pos)
                const genes = e?.genes === undefined ? null : checks.data(e.genes, "genes")
                const hp = e?.hp ?? null
                if (hp !== null && (!Number.isInteger(hp) || hp < 1 || hp > 65535)) throw err("ARGUMENT_INVALID", { detail: "a body's hp is a whole number, 1 to 65535" })
                const seed = e?.seed ?? null
                if (seed !== null && (!Number.isInteger(seed) || seed < 0 || seed > 0xffffffff)) throw err("ARGUMENT_INVALID", { detail: "a body's seed is a whole number, 0 to 4294967295" })
                const id = opts.channel.ask(Call["bodies.spawn"], world, name, ...p, genes, hp, seed)
                if (typeof id !== "number") throw err("PROTOCOL", { detail: "bodies.spawn didn't answer an id" })
                return handle(id, world, name)
            },
            /** The creatures within `radius` m of a place. */
            near(pos: unknown, radius: unknown): readonly Body[] {
                if (typeof radius !== "number" || !(radius > 0)) throw err("ARGUMENT_INVALID", { detail: "a radius is a number of metres" })
                const ids = opts.channel.ask(Call["bodies.near"], world, ...checks.vec3(pos), radius)
                if (!Array.isArray(ids)) throw err("PROTOCOL", { detail: "bodies.near didn't answer ids" })
                return Object.freeze(ids.map(id => {
                    const r = opts.channel.ask(Call["body.read"], id)
                    return handle(Number(id), world, Array.isArray(r) ? String(r[0]) : "?")
                }))
            },
            on: everywhereOn,
        })
    }

    /** A window: what was heard of bodies, to their handlers and everyone's. A died body is gone after. */
    function step(happened: readonly Happening[], playerOf: (name: string) => unknown): void {
        for (const h of happened) {
            if (h.kind !== "bodyHurt" && h.kind !== "bodyDied" && h.kind !== "bodyBroke") continue
            const known = held.get(h.id)
            if (!known) continue // not one a mod made or asked after
            if (h.kind === "bodyHurt") {
                const e = Object.freeze({
                    body: known.body, hp: h.hp, damage: h.damage, player: h.player === null ? undefined : playerOf(h.player), part: h.part ?? undefined,
                })
                known.sets.hurt.run(e)
                everywhere.hurt.run(e)
            } else if (h.kind === "bodyDied") {
                const e = Object.freeze({ body: known.body, player: h.player === null ? undefined : playerOf(h.player) })
                known.gone()
                known.sets.died.run(e)
                everywhere.died.run(e)
            } else {
                const e = Object.freeze({ body: known.body, pos: h.pos, block: h.block })
                known.sets.broke.run(e)
                everywhere.broke.run(e)
            }
        }
    }

    /** A body a mod holds, by id. */
    const known = (id: number): Body | undefined => held.get(id)?.body

    return { of: of, step: step, known: known }
}

export type BodiesT = ReturnType<typeof Bodies>
