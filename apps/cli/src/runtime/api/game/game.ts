import type { ChannelT, Step } from "../../channel"
import type { SceneDecl, SceneLib } from "./scene"
import type { RunningT } from "../../running"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { HandlersT } from "../handlers"
import { Commands } from "./commands"
import { Keys } from "./keys"
import { Panels } from "./panels"
import { Players } from "./players"
import { Time } from "./time"
import { Worlds } from "./worlds"
import { Wants } from "../wants"
import type { Substance } from "../content/substances"
import type { Pieces } from "./ui"
import { Stage, type FilmDef } from "../film"
import type { Node } from "../shape"

type GameOpts = {
    /** Every mod's name, in load order. */
    mods: readonly string[]
    channel: ChannelT
    running: RunningT
    handlers: HandlersT
    /** A mod's sound's media name ("hello:door"); throws for one there isn't. */
    sound: (name: unknown) => string
    substance: (id: unknown) => Substance
    /** What scenes are built from: things, styles, prefabs by name. */
    lib: SceneLib
    scene: (name: string) => SceneDecl
    /** The node behind a shape handle (the `shape` global's): what world.lay lays. */
    shape: (v: unknown, at: string) => Node
    /** Every mod's own view pieces, by name ("horde:points"): what kind each is. */
    pieces: Pieces
    /** A declared film, by name (content.films). */
    film: (name: string) => FilmDef
    /** A mod's track's media, by its name ("horde:shredder"); throws ASSET_MISSING. */
    track: (name: unknown) => string
}

/** Game — what's being played: the `game` global, its players and its clock. */
export function Game(opts: GameOpts) {
    const wants = Wants({ channel: opts.channel })
    const worlds = Worlds({ channel: opts.channel, running: opts.running, handlers: opts.handlers, wants: wants, sound: opts.sound, substance: opts.substance, lib: opts.lib, scene: opts.scene, shape: opts.shape })
    const keys = Keys({ channel: opts.channel, running: opts.running, wants: wants })
    const panels = Panels({ channel: opts.channel, running: opts.running, wants: wants, pieces: opts.pieces })
    const time = Time({ running: opts.running, channel: opts.channel, mods: opts.mods })
    const stage = Stage({ channel: opts.channel, after: (seconds, fn) => time.api.after({ seconds: seconds }, fn) })
    const players = Players({ stage: stage, film: opts.film, channel: opts.channel, handlers: opts.handlers, worlds: worlds, wants: wants, running: opts.running, pieces: opts.pieces, panels: panels, track: opts.track })
    const commands = Commands({ channel: opts.channel, running: opts.running, players: players.api })

    const api = Object.freeze({
        players: players.api,
        time: time.api,
        announce: (message: string) => opts.channel.tell(Call["game.announce"], String(message)),
        worlds: worlds.api,
        commands: commands.api,
        keys: keys.api,
        get system() { return checks.unwired("game.system") },
        snapshot: () => checks.unwired("game.snapshot"),
        reset: () => checks.unwired("game.reset"),
        stop: () => checks.unwired("game.stop"),
    })

    /** A window: who came and went, what they typed, then the clock. */
    function step(step: Step): void {
        wants.flush()
        players.step(step)
        stage.step(step.happened)
        worlds.step(step.happened, players.api.get)
        commands.step(step.happened)
        const toast = (player: string, text: string) => players.api.get(player)?.ui.toast(text)
        panels.step(step.happened, toast)
        keys.step(step.happened, players.api.get, toast)
        time.step(step.now, step.dt)
    }

    return { api: api, step: step, stage: stage }
}

export type GameT = ReturnType<typeof Game>
