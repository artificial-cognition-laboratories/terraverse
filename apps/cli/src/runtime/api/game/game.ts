import type { ChannelT, Step } from "../../channel"
import type { RunningT } from "../../running"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { HandlersT } from "../handlers"
import { Commands } from "./commands"
import { Players } from "./players"
import { Time } from "./time"
import { Worlds } from "./worlds"
import { Wants } from "../wants"
import type { Substance } from "../content/substances"

type GameOpts = {
    /** Every mod's name, in load order. */
    mods: readonly string[]
    channel: ChannelT
    running: RunningT
    handlers: HandlersT
    /** A mod's sound's media name ("hello:door"); throws for one there isn't. */
    sound: (name: unknown) => string
    substance: (id: unknown) => Substance
}

/** Game — what's being played: the `game` global, its players and its clock. */
export function Game(opts: GameOpts) {
    const wants = Wants({ channel: opts.channel })
    const worlds = Worlds({ channel: opts.channel, running: opts.running, handlers: opts.handlers, wants: wants, sound: opts.sound, substance: opts.substance })
    const players = Players({ channel: opts.channel, handlers: opts.handlers, worlds: worlds, wants: wants, running: opts.running })
    const time = Time({ running: opts.running, channel: opts.channel, mods: opts.mods })
    const commands = Commands({ channel: opts.channel, running: opts.running, players: players.api })

    const api = Object.freeze({
        players: players.api,
        time: time.api,
        announce: (message: string) => opts.channel.tell(Call["game.announce"], String(message)),
        worlds: worlds.api,
        commands: commands.api,
        get system() { return checks.unwired("game.system") },
        snapshot: () => checks.unwired("game.snapshot"),
        reset: () => checks.unwired("game.reset"),
        stop: () => checks.unwired("game.stop"),
    })

    /** A window: who came and went, what they typed, then the clock. */
    function step(step: Step): void {
        wants.flush()
        players.step(step)
        worlds.step(step.happened, players.api.get)
        commands.step(step.happened)
        time.step(step.now, step.dt)
    }

    return { api: api, step: step }
}

export type GameT = ReturnType<typeof Game>
