import { cpSync, existsSync, mkdirSync, mkdtempSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { err } from "../../errors"
import type { View } from "../../runtime/api/game/scene/views"
import type { EngineT } from "../engine"
import type { PreparedServer } from "../project"
import { bootDisplay } from "./display"

const SCREEN = { w: 1280, h: 720 }
/** s the game settles before the first view: the land made, the scene built, the far view in. */
const SETTLE = 25
/** s held on each view before its picture: the light and the far view catch up. */
const HOLD = 2

/**
 * Render — a scene's named views drawn by the game itself (terra view --render): the server's mods run with their
 * rules off (runtime/viewing.ts), the scene built where the player first stands, the player put at its origin, and
 * a picture from each view (the engine's look_shots, each view's eye given). One run of the game for each hour its
 * views are seen at, on a display of its own, never the desktop's. Its log is kept beside the pictures.
 */
export function Render(opts: { engine: EngineT }) {
    async function render(o: { scene: string; views: readonly View[]; server: PreparedServer; out: string }): Promise<Record<string, string>> {
        if (!o.views.length) return {}
        const display = await bootDisplay({ screen: SCREEN })
        const home = mkdtempSync(join(tmpdir(), "terra-render-"))
        const pictures: Record<string, string> = {}
        try {
            const hours = [...new Set(o.views.map(v => v.hour))]
            for (const hour of hours) {
                const views = o.views.filter(v => v.hour === hour)
                const taken = await run({ ...o, views: views, hour: hour, home: home, display: display })
                views.forEach((v, i) => {
                    const file = join(o.out, `view-${v.name.replace(/[^a-z0-9_-]+/gi, "-")}.png`)
                    cpSync(taken[i]!, file)
                    pictures[`view ${v.name}`] = file
                })
            }
            return pictures
        } finally {
            display.stop()
            rmSync(home, { recursive: true, force: true })
        }
    }

    async function run(o: { scene: string; views: readonly View[]; hour: number | null; server: PreparedServer; out: string; home: string; display: Awaited<ReturnType<typeof bootDisplay>> }): Promise<string[]> {
        const tag = o.hour === null ? "world" : `h${o.hour}`
        const shots = join(o.home, `shots-${tag}`)
        const world = join(o.home, `world-${tag}`)
        mkdirSync(shots, { recursive: true })
        mkdirSync(world, { recursive: true })
        const conf = join(o.home, `render-${tag}.conf`)
        writeFileSync(conf, [
            `screen_w = ${SCREEN.w}`, `screen_h = ${SCREEN.h}`, "fullscreen = false",
            `look_shots = ${SETTLE}`, `look_hold = ${HOLD}`, "look_bare = true", `screenshot_path = ${shots}`,
            `look_views = ${o.views.map(spell).join(", ")}`,
            ...(o.hour === null ? [] : [`world_start_time = ${Math.round(o.hour * 1000) % 24000}`, "time_speed = 0"]),
            "",
        ].join("\n"))
        const said = join(o.home, `built-${tag}.json`)
        const log: string[] = []
        const engine = opts.engine.start({
            mode: "game", port: 0, server: o.server, world: world, output: line => log.push(line),
            elsewhere: {
                config: conf,
                env: o.display.env({ ...process.env, TERRAVERSE_HOME: join(o.home, "home"), TERRA_VIEW: JSON.stringify({ scene: o.scene, said: said }) }),
                wrap: o.display.wrap,
            },
        })
        // the land, the scene, each view held, and some to spare; past that it's stuck
        const limit = setTimeout(() => engine.stop(), (SETTLE + HOLD * o.views.length + 120) * 1000)
        const code = await engine.exited.finally(() => clearTimeout(limit))
        const logFile = join(o.out, `render-${tag}.log`)
        writeFileSync(logFile, log.join("\n") + "\n")
        const built = existsSync(said)
        const taken = existsSync(shots) ? readdirSync(shots).filter(f => f.endsWith(".png")).sort().map(f => join(shots, f)) : []
        if (!built || taken.length !== o.views.length)
            throw err("RENDER_FAILED", { detail: `${o.scene}: ${built ? "built" : "never built"}, ${taken.length} of ${o.views.length} pictures, exit ${code}; its log: ${logFile}` })
        return taken
    }

    return { render: render }
}

export type RenderT = ReturnType<typeof Render>

/**
 * A view as look_views spells it: "yaw pitch x y z", its eye from where the player was put (the scene's origin, a
 * block up: its feet half a block over the ground's top, a node's centre being its whole number). Yaw 0 looks
 * north (+z) and turns toward west; pitch is down.
 */
function spell(v: View): string {
    const [dx, dy, dz] = [v.toward[0] - v.from[0], v.toward[1] - v.from[1], v.toward[2] - v.from[2]]
    const yaw = Math.atan2(-dx, dz) * 180 / Math.PI
    const pitch = -Math.atan2(dy, Math.hypot(dx, dz)) * 180 / Math.PI
    const f = (n: number) => n.toFixed(3)
    return `${f(yaw)} ${f(pitch)} ${f(v.from[0])} ${f(v.from[1] - 0.5)} ${f(v.from[2])}`
}
