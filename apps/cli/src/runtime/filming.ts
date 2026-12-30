import { writeFileSync } from "node:fs"
import { err } from "../errors"
import type { ApiT } from "./api"
import type { FilmDef, Report, SetT, Take } from "./api/film"
import type { Player } from "./api/game/players"
import type { ChannelT } from "./channel"
import { Call, Level } from "./wire"

/** What terra film asks of a runtime: a film's shots, each with where its frames go, and the file to say how it went in. */
export type FilmAsk = { readonly film: string; readonly shots: readonly { readonly shot: string; readonly take: Take }[]; readonly said: string }
/** What it says: each shot's report, and what stopped it, if anything did. */
export type FilmSaid = { readonly shots: Readonly<Record<string, Report>>; readonly error: string | null }

/** TERRA_FILM, checked at the seam: none when it isn't set. */
export function filmAsk(env: string | undefined): FilmAsk | null {
    if (env === undefined || env === "") return null
    let parsed: unknown
    try {
        parsed = JSON.parse(env)
    } catch (error) {
        throw err("USAGE", { detail: `TERRA_FILM isn't JSON: ${env}`, cause: error })
    }
    const { film, shots, said } = (parsed ?? {}) as { film?: unknown; shots?: unknown; said?: unknown }
    if (typeof film !== "string" || !Array.isArray(shots) || !shots.length || typeof said !== "string" || !said)
        throw err("USAGE", { detail: `TERRA_FILM is { "film", "shots": [{ "shot", "take" }], "said" }, not ${env}` })
    return parsed as FilmAsk
}

/**
 * Filming — a film shot (terra film): the mods' rules are off, so nothing but this runs on a join. The first player
 * in is the camera: unseen, over the film's set, its scene built there. Each shot asked for is staged in turn, the
 * client taking its frames; then how it went is written in the file terra named, and the game closes.
 */
export function Filming(opts: { api: ApiT; channel: ChannelT; ask: FilmAsk }) {
    let started = false

    async function film(player: Player): Promise<Record<string, Report>> {
        const def = opts.api.content.film(opts.ask.film)
        opts.channel.ask(Call["camera.unseen"], player.name, 1)
        opts.api.globals.game.worlds.wild(def.set.wild)
        const set = await place(player, def)
        const reports: Record<string, Report> = {}
        for (const { shot, take } of opts.ask.shots) {
            reports[shot] = await opts.api.stage.shoot({ player: player, film: def, shot: shot, set: set, take: take })
            if (reports[shot].skipped) throw err("FILM_FAILED", { detail: `${def.name}/${shot} was cut short: the game stopped filming it` })
            opts.channel.log(Level.info, "", `film: ${def.name}/${shot} shot`)
        }
        return reports
    }

    async function place(player: Player, def: FilmDef): Promise<SetT> {
        const { near, at } = def.set
        const world = def.set.world === null ? home() : opts.api.globals.game.worlds.get(def.set.world)
        const [x, , z] = near ? world.near(...near) : at ? [at[0], 0, at[1]] : world.spawn.map(Math.floor) as [number, number, number]
        const origin = [x, world.ground(x, z), z] as const
        player.place([x, origin[1] + 2, z])
        if (def.set.scene === null) return { world: world, origin: origin, scene: null }
        // (a scene's origin is its ground's top block, one under where feet stand)
        const base = [x, Math.floor(origin[1]) - 1, z] as const
        const scene = world.scenes.place(def.set.scene, base)
        await scene.build()
        return { world: world, origin: base, scene: scene }
    }

    /** The first of its worlds, the home. (One just in isn't anywhere yet: never where they are.) */
    function home() {
        const [first] = opts.api.globals.game.worlds.list()
        if (!first) throw err("WORLD_UNKNOWN", { detail: "there's no world to film" })
        return first
    }

    return {
        start(): void {
            opts.api.globals.game.players.on("join", async player => {
                if (started) return
                started = true
                let said: FilmSaid
                try {
                    said = { shots: await film(player), error: null }
                } catch (error) {
                    said = { shots: {}, error: error instanceof Error ? error.message : String(error) }
                }
                writeFileSync(opts.ask.said, JSON.stringify(said))
                await opts.channel.ready()
                opts.channel.tell(Call["camera.end"], player.name)
            })
        },
    }
}
