// A fixed frame scenario, run as the game's `perf_frames` does it (client/app/boot/frames.h): a local game of a
// world made from its code, on a headless display (display.ts), at the reference settings, its camera taken
// through a list of legs. Its home is kept (.output/perf/homes/<name>-<code>): the first run ever makes the land,
// every later one opens it made, as bun dev --continue does, in seconds. What comes back is each leg's phase.
//   bun perf:frames and bun perf:march are its two scenarios.
import { createHash } from "node:crypto"
import { cpSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { Display, type DisplayKind } from "./display"

// The settings the 90 fps target is held at (tests/benchmarks/README.md): the developer's, set 2026-12-21, as they
// play now since 2026-12-23 (coarser voxels, boxes not smooth far off, a 2 km horizon, multisampled)
export const REFERENCE = "voxel_pixels = 3\nfar_voxel_pixels = 3\nfar_smooth = false\nviewing_range = 100\nfar_view_max = 2000\n"
    + "far_detail_hold = 40\nantialiasing = fsaa\nfov = 90\n"

/** A leg as boot::Frames::Leg reads it: `at` nodes (from where the player stood unless `relative` is false), degrees, seconds. */
export type Leg = {
    name: string, at?: [number, number, number], relative?: boolean, yaw?: number, pitch?: number,
    velocity?: [number, number, number], warm?: number, hold?: number, census?: number, near_only?: boolean,
}
export type Column = number[]
export type Phase = { frame_ms: Column, zones: Record<string, Column>, counters: Record<string, Column>, settled: boolean }
export type Screen = { w: number, h: number }

export type ScenarioOpts = {
    name: string                 // its logs' names: .output/perf/<name>-<pass>.txt
    root: string                 // the checkout
    code: string                 // the world code
    atlas: string                // its planet_atlas
    window?: string              // its planet_window, when its legs are where a played world's grid was laid (engine/open.cpp)
    legs: Leg[]
    screen: Screen
    display: DisplayKind
    cpus?: number                // pinned to the first n
    settle: number               // s the world's given to settle before the first leg
    warmUp?: boolean             // a first pass that only makes the land (default): off where each leg waits for its own
    nearOnly?: boolean           // the start waits for the near world alone (the far view's queue never empties)
    settings?: string            // more settings, after the reference ("key = value" lines): what a change is tried with
}

export async function Scenario(o: ScenarioOpts) {
    const out = join(o.root, ".output/perf")
    mkdirSync(out, { recursive: true })
    // (kept, keyed by what makes its land: FRESH=1 starts it again)
    const key = createHash("sha256").update(`${o.code} ${o.atlas} ${o.window ?? ""}`).digest("hex").slice(0, 12)
    const home = join(out, "homes", `${o.name}-${key}`)
    if (process.env.FRESH) rmSync(home, { recursive: true, force: true })
    mkdirSync(home, { recursive: true })
    const engine = join(o.root, `.output/bin/.${o.name}-${process.pid}`)
    cpSync(join(o.root, ".output/bin/terraverse"), engine)
    const display = await Display({ kind: o.display, screen: o.screen })
    const legsSeconds = o.legs.reduce((s, l) => s + (l.warm ?? 0) + (l.hold ?? 10) + (l.census ?? 0) * 0.5, 0)
    try {
        const world = join(home, "world")
        if (!existsSync(join(world, "map_meta.txt"))) {
            mkdirSync(world, { recursive: true })
            writeFileSync(join(world, "world.mt"), "gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n")
            writeFileSync(join(world, "map_meta.txt"), `mg_name = terra\nmgterra_code = ${o.code}\nseed = 1\nplanet_atlas = ${o.atlas}\n[end_of_params]\n`)
            if (o.window) writeFileSync(join(world, "planet_window"), o.window)
        }
        const report = join(home, "frames.json")
        const legs = join(home, "legs.json")
        writeFileSync(legs, JSON.stringify(o.legs))
        const conf = join(home, "frames.conf")
        // no vsync or cap: what a frame costs, not what it waits for
        writeFileSync(conf, `screen_w = ${o.screen.w}\nscreen_h = ${o.screen.h}\nfullscreen = false\nvsync = false\nfps_max = 1000\nfps_max_unfocused = 1000\n`
            + REFERENCE + (o.settings ?? "") + `perf_frames = ${report}\nperf_frames_legs = ${legs}\nperf_boot_limit = ${o.settle}\nperf_boot_near_only = ${o.nearOnly === true}\n`)
        const args = [engine, "--config", conf, "--go", "--info", "--world", world, "--gameid", "terraverse"]
        const pinned = o.cpus ? ["taskset", "-c", `0-${o.cpus - 1}`, ...args] : args
        const homeDir = join(home, "home")
        const wall: number[] = []
        for (const pass of o.warmUp === false ? ["measured"] : ["warm-up", "measured"]) {
            rmSync(report, { force: true })
            console.log(`== ${pass}: ${o.code} at ${o.screen.w}x${o.screen.h}, drawn ${display.kind === "gpu" ? "by the GPU" : "in software (Xvfb)"}`)
            const started = performance.now()
            const done = Bun.spawnSync(display.command(pinned), {
                env: display.env({ ...process.env, TERRAVERSE_HOME: homeDir }),
                stdout: "pipe", stderr: "pipe", timeout: (o.settle + legsSeconds + 300) * 1000,
            })
            wall.push(Math.round(performance.now() - started) / 1000)
            const said = done.stdout.toString() + done.stderr.toString()
            const log = join(out, `${o.name}-${pass}.txt`)
            writeFileSync(log, said)
            if (!existsSync(report)) {
                console.error(said.split("\n").slice(-30).join("\n"))
                throw new Error(`the game wrote no frames report (${pass}, exit ${done.exitCode}); its log: ${log}`)
            }
        }
        // (kept: every frame's zones and counters, for what the summary doesn't show)
        cpSync(report, join(out, `${o.name}-report.json`))
        const data = JSON.parse(readFileSync(report, "utf8")) as { phases: Record<string, Phase> }
        return { phases: data.phases, wall: wall, out: out }
    } finally {
        display.stop()
        rmSync(engine, { force: true })
    }
}

export async function revision(root: string) {
    const rev = (await Bun.$`git -C ${root} rev-parse --short HEAD`.text()).trim()
    const dirty = (await Bun.$`git -C ${root} status --porcelain -- apps/game/src apps/game/library apps/cli/src registry/mods registry/shaders`.text()).trim() !== ""
    return { commit: rev, dirty: dirty }
}

/** The engine, terra and the runtime tree, unless BUILT=1 says they're current (at -j4: heavier pinned the machine). */
export async function build(root: string) {
    if (process.env.BUILT) return
    console.log("== building the engine and terra, and staging")
    await Bun.$`bash ${root}/apps/game/scripts/build.sh -j4`.quiet()
    await Bun.$`bun run build`.cwd(join(root, "apps/cli")).quiet()
    await Bun.$`bash ${root}/apps/game/scripts/stage-runtime.sh`.quiet()
}

export function percentile(sorted: number[], q: number): number {
    return sorted[Math.min(sorted.length - 1, Math.floor(q * sorted.length))]!
}

export function stats(column: Column) {
    const s = [...column].sort((a, b) => a - b)
    return { mean: column.reduce((a, b) => a + b, 0) / column.length, p50: percentile(s, 0.5), p90: percentile(s, 0.9), p99: percentile(s, 0.99), max: s[s.length - 1]! }
}

export function screen(given: string): Screen {
    const m = given.match(/^(\d+)x(\d+)$/)
    if (!m) throw new Error(`SCREEN is width x height (SCREEN=2560x1440), not "${given}"`)
    return { w: Number(m[1]), h: Number(m[2]) }
}
