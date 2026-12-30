import { appendFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { err } from "../../errors"
import type { FilmDef, Report } from "../../runtime/api/film"
import type { FilmAsk, FilmSaid } from "../../runtime/filming"
import type { EngineT } from "../engine"
import type { PreparedServer } from "../project"
import { bootDisplay } from "../view/display"
import type { Size } from "./encoder"

/** How a film's shot. */
export type Stock = {
    readonly size: Size
    readonly fps: number
    /** Pictures averaged into each frame: its blur, its soft edges, what's out of focus. */
    readonly sub: number
    /** Whether what's over the picture is on it. */
    readonly graphics: boolean
}
export type Roll = { readonly shot: string; readonly out: string; readonly only?: readonly number[] }

/** How long a frame's picture may take before the game's taken to be stuck, s; and a shot's land. */
const PICTURE_MOST = 0.6
const LAND_MOST = 420

/** Views averaged for the blur of what's out of focus, where a shot has any and none were asked for. */
const FOCUSED = 16
const subOf = (film: FilmDef, shot: string, stock: Stock) => stock.sub === 1 && (film.shots[shot]?.camera.aperture ?? 0) > 0 ? FOCUSED : stock.sub

/** How big a voxel's drawn, in pixels: the same share of any picture up to 1080p, so a draft shows the land the film will. */
const grain = (height: number) => {
    const share = Math.min(1, height / 1080)
    return [`voxel_pixels = ${(3 * share).toFixed(2)}`, `far_voxel_pixels = ${(2 * share).toFixed(2)}`]
}

/** What the game's drawn with: no frame has to come in time, so as fine as the machine holds. */
// (the block limit over twice what one shot sees: past it the client lets go of land the next shot still wants)
const FINE = [
    "viewing_range = 260", "client_mapblock_limit = 40000", "max_block_send_distance = 17", "max_block_generate_distance = 17", "far_view_memory = 640",
    "enable_dynamic_shadows = true", "shadow_map_max_distance = 200", "shadow_map_texture_size = 4096", "shadow_filters = 2", "shadow_update_frames = 1",
    "enable_waving_leaves = true", "enable_waving_plants = true", "show_debug = false",
]

/**
 * Shoot — the game run on a display of its own, never the desktop's, to film some of a film's shots (client/app/film):
 * the server's mods loaded with their rules off, the film's set made in a new world of its code, each shot's frames
 * written where its roll says. Its log is kept in `dir`.
 */
export async function shoot(opts: { engine: EngineT; server: PreparedServer; film: FilmDef; rolls: readonly Roll[]; stock: Stock; dir: string }): Promise<Readonly<Record<string, Report>>> {
    const { film, stock } = opts
    const home = mkdtempSync(join(tmpdir(), "terra-film-"))
    const display = await bootDisplay({ screen: stock.size })
    try {
        const world = join(home, "world")
        mkdirSync(world, { recursive: true })
        const conf = join(home, "film.conf")
        writeFileSync(conf, [
            `screen_w = ${stock.size.w}`, `screen_h = ${stock.size.h}`, "fullscreen = false", "film = true",
            "vsync = false", "fps_max = 1000", "fps_max_unfocused = 1000", "pause_on_lost_focus = false",
            ...FINE, ...grain(stock.size.h), "",
        ].join("\n"))
        const said = join(home, "said.json")
        const ask: FilmAsk = {
            film: film.name, said: said,
            shots: opts.rolls.map(r => ({ shot: r.shot, take: { out: r.out, size: [stock.size.w, stock.size.h], fps: stock.fps, sub: subOf(film, r.shot, stock), shutter: 0.5, graphics: stock.graphics, only: r.only } })),
        }
        // (kept as it comes, so a shoot that's stuck can be read)
        const logFile = join(opts.dir, "film.log")
        writeFileSync(logFile, "")
        const code = film.set.code ?? opts.server.config.code
        const engine = opts.engine.start({
            mode: "game", port: 0, server: { ...opts.server, config: { ...opts.server.config, code: code } }, world: world, output: line => appendFileSync(logFile, `${line}\n`),
            elsewhere: { config: conf, env: display.env({ ...process.env, TERRAVERSE_HOME: join(home, "home"), TERRA_FILM: JSON.stringify(ask) }), wrap: display.wrap },
        })
        const pictures = opts.rolls.reduce((n, r) => n + (r.only?.length ?? Math.round((film.shots[r.shot]?.seconds ?? 0) * stock.fps)) * subOf(film, r.shot, stock), 0)
        const limit = setTimeout(() => engine.stop(), (LAND_MOST * opts.rolls.length + PICTURE_MOST * pictures) * 1000)
        // (told to stop, it takes the game it started with it)
        const stop = () => { engine.stop() }
        process.on("SIGTERM", stop).on("SIGINT", stop)
        const exit = await engine.exited.finally(() => {
            clearTimeout(limit)
            process.off("SIGTERM", stop).off("SIGINT", stop)
        })
        const how = existsSync(said) ? JSON.parse(readFileSync(said, "utf8")) as FilmSaid : null
        if (!how) throw err("FILM_FAILED", { detail: `${film.name}: the game closed before its last shot was done (exit ${exit}); its log: ${logFile}` })
        if (how.error !== null) throw err("FILM_FAILED", { detail: `${film.name}: ${how.error}; the game's log: ${logFile}` })
        return how.shots
    } finally {
        display.stop()
        rmSync(home, { recursive: true, force: true })
    }
}
