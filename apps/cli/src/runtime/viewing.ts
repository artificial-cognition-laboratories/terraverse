import { writeFileSync } from "node:fs"
import { err } from "../errors"
import type { ApiT } from "./api"
import type { ChannelT } from "./channel"
import { Level } from "./wire"

/** What terra view --render asks of a runtime: the scene to build where the player first stands, and the file to say it's built in. */
export type ViewAsk = { readonly scene: string; readonly said: string }

/** TERRA_VIEW, checked at the seam: none when it isn't set. */
export function viewAsk(env: string | undefined): ViewAsk | null {
    if (env === undefined || env === "") return null
    let parsed: unknown
    try {
        parsed = JSON.parse(env)
    } catch (error) {
        throw err("USAGE", { detail: `TERRA_VIEW isn't JSON: ${env}`, cause: error })
    }
    const { scene, said } = (parsed ?? {}) as { scene?: unknown; said?: unknown }
    if (typeof scene !== "string" || !scene || typeof said !== "string" || !said)
        throw err("USAGE", { detail: `TERRA_VIEW is { "scene": "<name>", "said": "<file>" }, not ${env}` })
    return { scene: scene, said: said }
}

/**
 * Viewing — a scene built to be looked at (terra view --render): the mods' rules are off, so nothing but this
 * runs on a join. The first player in has the scene built with its origin under their feet, then stands at that
 * origin, where the engine's shots take each view from. Said in the log, and in the file terra named, so it
 * knows the pictures are of the scene.
 */
export function Viewing(opts: { api: ApiT; channel: ChannelT; ask: ViewAsk }) {
    let done = false
    return {
        start(): void {
            opts.api.globals.game.players.on("join", async player => {
                if (done) return
                done = true
                const [x, y, z] = player.position
                const origin: [number, number, number] = [Math.floor(x), Math.floor(y) - 1, Math.floor(z)]
                const scene = player.world.scenes.place(opts.ask.scene, origin)
                await scene.build()
                player.place([origin[0], origin[1] + 1, origin[2]])
                opts.channel.log(Level.info, "", `view: ${opts.ask.scene} built at ${origin.join(" ")}`)
                writeFileSync(opts.ask.said, JSON.stringify({ scene: opts.ask.scene, origin: origin }))
            })
        },
    }
}
