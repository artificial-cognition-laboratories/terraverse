import { err } from "../../../errors"
import type { ChannelT, Step } from "../../channel"
import { Call } from "../../wire"
import { checks } from "../checks"
import { Refused } from "../refused"
import type { Disposer, HandlersT } from "../handlers"
import type { Vec3, World, WorldsT } from "./worlds"

export type Player = {
    readonly name: string
    readonly connected: boolean
    readonly position: Vec3
    readonly world: World
    place(pos: Vec3, world?: World): void
    tell(message: string): void
    can(permission: string): boolean
    kick(reason: string): void
}

/** Players — who's in the game: the `game.players` global, kept by each window's joins and leaves. */
export function Players(opts: { channel: ChannelT; handlers: HandlersT; worlds: WorldsT }) {
    const present = new Map<string, PlayerHandle>()
    const joins = opts.handlers.set<[Player]>()
    const leaves = opts.handlers.set<[Player]>()
    let seeded = false

    const api = Object.freeze({
        on(event: unknown, fn: (player: Player) => unknown): Disposer {
            checks.function(fn, "players.on's handler")
            if (event === "join") return joins.add(fn)
            if (event === "leave") return leaves.add(fn)
            throw err("ARGUMENT_INVALID", { detail: `players.on has no event ${JSON.stringify(event)}` })
        },
        list: (): readonly Player[] => [...present.values()].map(p => p.player),
        get: (name: string): Player | undefined => present.get(name)?.player,
    })

    function step(step: Step): void {
        // A sidecar started, or restarted, under a running universe: whoever's here is
        // here, without a join. Handlers greet arrivals, not a reload.
        if (!seeded) {
            seeded = true
            const names = opts.channel.ask(Call["players.list"])
            if (!Array.isArray(names)) throw err("PROTOCOL", { detail: "players.list didn't answer a list" })
            for (const name of names) present.set(String(name), PlayerOf({ name: String(name), channel: opts.channel, worlds: opts.worlds }))
        }
        for (const happening of step.happened) {
            if (happening.kind === "join") {
                const handle = present.get(happening.player) ?? PlayerOf({ name: happening.player, channel: opts.channel, worlds: opts.worlds })
                present.set(happening.player, handle)
                joins.run(handle.player)
            } else if (happening.kind === "leave") {
                const handle = present.get(happening.player)
                if (!handle) continue
                present.delete(happening.player)
                handle.left()
                leaves.run(handle.player)
            }
        }
    }

    return { api: api, step: step }
}

export type PlayersT = ReturnType<typeof Players>
type PlayerHandle = ReturnType<typeof PlayerOf>

/** One player, as mods hold them: still there to read after they've left, and saying so. */
function PlayerOf(opts: { name: string; channel: ChannelT; worlds: WorldsT }) {
    let connected = true

    function here(): void {
        if (!connected) throw err("PLAYER_GONE", { detail: `${opts.name} has left` })
    }

    const player: Player = Object.freeze({
        name: opts.name,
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
    })

    return { player: player, left: () => { connected = false } }
}
