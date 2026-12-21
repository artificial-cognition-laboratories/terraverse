// The settings the 90 fps target is held at (tests/benchmarks/README.md): the developer's, set 2026-12-21
const REFERENCE = "voxel_pixels = 2\nfar_voxel_pixels = 1\nfar_smooth = true\nviewing_range = 100\n"

// What a frame of the far view costs, over a fixed route, as `bun perf:frames`. A local game of
// a fixed world on a headless display (lib/display.ts), the engine's `perf_frames`
// (client/app/boot/frames.h): once the world and far view have settled, the camera stands still
// at the horizon, then flies a straight line at a fixed speed; every frame of each phase is kept.
// Read here: frame time p50/p90/p99, the main thread's far-view zones per frame (mean, p99), the
// far draws and triangles, and each GPU zone's time. Per phase a table, .output/perf/frames-<phase>.json,
// and keys (frames.still.frame.p99, frames.move.far.render.mean) appended to .output/perf/history.jsonl.
//   [CODE=TF28.dGVycmE] [SCREEN=2560x1440] [STILL=20] [MOVE=25] [SPEED=30] [CPUS=8] [GPU=gpu|soft] [BUILT=1] bun perf:frames
import { appendFileSync, cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { Display, displayKind } from "../lib/display"

const root = (await Bun.$`git rev-parse --show-toplevel`.text()).trim()
const env = process.env
const opts = {
    code: env.CODE ?? "TF28.dGVycmE",
    screen: screen(env.SCREEN ?? "2560x1440"),
    still: Number(env.STILL ?? 20),
    move: Number(env.MOVE ?? 25),
    speed: Number(env.SPEED ?? 30),
    cpus: env.CPUS ? Number(env.CPUS) : undefined,
    display: displayKind(env.GPU),
}
// the atlas for TF28's size (16384 round), as check:terragen lays it
const ATLAS = "atlas-v2 radius=2607.5945876176133 segments=24 capLatitude=85 core=651.8986469044033 rounding=0.95 height=256"
// zone name -> key part
const ZONES: Record<string, string> = {
    "Far view update": "far.update", "Far view render": "far.render", "Far view: land": "far.land", "Far view: place": "far.place",
    "Far view: choose": "far.choose", "Far view: want": "far.want", "Far view: roots": "far.roots", "Draw world": "draw.world",
}
const PHASES = ["still", "moving"] as const
const PHASE_KEY = { still: "still", moving: "move" } as const

type Column = number[]
type Phase = { frame_ms: Column, zones: Record<string, Column>, counters: Record<string, Column> }
type Result = { key: string, unit: string, ms: number }

const out = join(root, ".output/perf")
mkdirSync(out, { recursive: true })
if (!env.BUILT) {
    console.log("== building the engine and terra, and staging")
    await Bun.$`bash ${root}/apps/game/scripts/build.sh -j${navigator.hardwareConcurrency}`.quiet()
    await Bun.$`bun run build`.cwd(join(root, "apps/cli")).quiet()
    await Bun.$`bash ${root}/apps/game/scripts/stage-runtime.sh`.quiet()
}
const rev = (await Bun.$`git -C ${root} rev-parse --short HEAD`.text()).trim()
const dirty = (await Bun.$`git -C ${root} status --porcelain -- apps/game/src apps/game/library apps/cli/src registry/mods`.text()).trim() !== ""
const home = mkdtempSync(join(tmpdir(), "frames-perf-"))
const engine = join(root, `.output/bin/.frames-${process.pid}`)
cpSync(join(root, ".output/bin/terraverse"), engine)
const world = join(home, "world")
const display = await Display({ kind: opts.display, screen: opts.screen })
try {
    mkdirSync(world, { recursive: true })
    writeFileSync(join(world, "world.mt"), "gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n")
    writeFileSync(join(world, "map_meta.txt"), `mg_name = terra\nmgterra_code = ${opts.code}\nseed = 1\nplanet_atlas = ${ATLAS}\n[end_of_params]\n`)
    const report = join(home, "frames.json")
    const conf = join(home, "frames.conf")
    // no vsync or cap: what a frame costs, not what it waits for; and the reference settings the target is set at
    // (tests/benchmarks/README.md: the developer's own, finer than the defaults: near voxels at 2 px, far at 1)
    writeFileSync(conf, `screen_w = ${opts.screen.w}\nscreen_h = ${opts.screen.h}\nfullscreen = false\nvsync = false\nfps_max = 1000\nfps_max_unfocused = 1000\n`
        + REFERENCE
        + `perf_frames = ${report}\nperf_frames_still = ${opts.still}\nperf_frames_move = ${opts.move}\nperf_frames_speed = ${opts.speed}\nperf_boot_limit = 240\n`)
    const args = [engine, "--config", conf, "--go", "--info", "--world", world, "--gameid", "terraverse"]
    const pinned = opts.cpus ? ["taskset", "-c", `0-${opts.cpus - 1}`, ...args] : args
    // a first run makes the world's far tiles and the land (kept in the home): the measured one is the second, as warm as perf:boot's
    const homeDir = join(home, "home")
    const wall: number[] = []
    for (const pass of ["warm-up", "measured"]) {
        rmSync(report, { force: true })
        console.log(`== ${pass}: ${opts.code} at ${opts.screen.w}x${opts.screen.h}, drawn ${display.kind === "gpu" ? "by the GPU" : "in software (Xvfb)"}`)
        const started = performance.now()
        const done = Bun.spawnSync(display.command(pinned), {
            env: display.env({ ...env, TERRAVERSE_HOME: homeDir }),
            stdout: "pipe", stderr: "pipe", timeout: (240 + opts.still + opts.move + 120) * 1000,
        })
        wall.push(Math.round(performance.now() - started) / 1000)
        const said = done.stdout.toString() + done.stderr.toString()
        writeFileSync(join(out, `frames-${pass}.txt`), said)
        if (!existsSync(report)) {
            console.error(said.split("\n").slice(-30).join("\n"))
            throw new Error(`the game wrote no frames report (${pass}, exit ${done.exitCode}); its log: ${join(out, `frames-${pass}.txt`)}`)
        }
    }
    const data = JSON.parse(readFileSync(report, "utf8")) as { phases: Record<string, Phase> }
    const results: Result[] = []
    for (const phase of PHASES) {
        const p = data.phases[phase]
        if (!p || p.frame_ms.length === 0) throw new Error(`the ${phase} phase kept no frames`)
        const rows = summarise(PHASE_KEY[phase], p)
        results.push(...rows.results)
        writeFileSync(join(out, `frames-${PHASE_KEY[phase]}.json`), JSON.stringify({ at: new Date().toISOString(), commit: rev, dirty: dirty, screen: `${opts.screen.w}x${opts.screen.h}`, code: opts.code,
            frames: p.frame_ms.length, results: rows.results }, null, 1))
        console.log(`\n${phase} (${p.frame_ms.length} frames)`)
        console.log(rows.table)
    }
    appendFileSync(join(out, "history.jsonl"), JSON.stringify({ at: new Date().toISOString(), commit: rev, dirty: dirty, results: results }) + "\n")
    console.log(`\nwall ${wall.join(" s + ")} s; ${join(out, "frames-<still|move>.json")}, and appended to ${join(out, "history.jsonl")}`)
} finally {
    display.stop()
    rmSync(home, { recursive: true, force: true })
    rmSync(engine, { force: true })
}

function percentile(sorted: number[], q: number): number {
    return sorted[Math.min(sorted.length - 1, Math.floor(q * sorted.length))]!
}

function stats(column: Column) {
    const s = [...column].sort((a, b) => a - b)
    return { mean: column.reduce((a, b) => a + b, 0) / column.length, p50: percentile(s, 0.5), p90: percentile(s, 0.9), p99: percentile(s, 0.99), max: s[s.length - 1]! }
}

/** "Draws: Far view [#]" -> "draws.far-view" */
function slug(name: string): string {
    return name.toLowerCase().replace(/ \[[^\]]*\]$/, "").replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "")
}

function summarise(phase: string, p: Phase) {
    const results: Result[] = []
    const lines: string[] = []
    const add = (label: string, key: string, unit: string, column: Column, p99 = true) => {
        const s = stats(column)
        results.push({ key: `frames.${phase}.${key}.mean`, unit: unit, ms: s.mean })
        if (p99) results.push({ key: `frames.${phase}.${key}.p99`, unit: unit, ms: s.p99 })
        if (!/^(Far view|Draw world|Draws: (Far|frame|Map: solid)|Triangles: (Far|frame)|GPU: (Far view|frame|Draw3D|Map: solid))/.test(label)) return // (all are in the JSON)
        lines.push(`${label.padEnd(34)} mean ${s.mean.toFixed(3).padStart(9)}  p50 ${s.p50.toFixed(3).padStart(9)}  p90 ${s.p90.toFixed(3).padStart(9)}  p99 ${s.p99.toFixed(3).padStart(9)}  max ${s.max.toFixed(2).padStart(8)} ${unit}`)
    }
    const f = stats(p.frame_ms)
    for (const q of ["p50", "p90", "p99", "mean"] as const) results.push({ key: `frames.${phase}.frame.${q}`, unit: "ms", ms: f[q] })
    lines.push(`${"frame".padEnd(34)} mean ${f.mean.toFixed(3).padStart(9)}  p50 ${f.p50.toFixed(3).padStart(9)}  p90 ${f.p90.toFixed(3).padStart(9)}  p99 ${f.p99.toFixed(3).padStart(9)}  max ${f.max.toFixed(2).padStart(8)} ms`)
    for (const [zone, key] of Object.entries(ZONES)) {
        const col = p.zones[zone]
        if (col) add(zone, key, "ms", col)
        else lines.push(`${zone.padEnd(34)} (never ran)`)
    }
    for (const [name, col] of Object.entries(p.counters)) {
        if (name.startsWith("GPU: ")) add(name, `gpu.${slug(name.slice(5))}`, "ms", col.map(v => v / 1000))
        else if (name.startsWith("Draws: ") || name.startsWith("Triangles: ")) add(name, slug(name), "#", col, false)
    }
    return { results: results, table: lines.join("\n") }
}

function screen(given: string) {
    const m = given.match(/^(\d+)x(\d+)$/)
    if (!m) throw new Error(`SCREEN is width x height (SCREEN=2560x1440), not "${given}"`)
    return { w: Number(m[1]), h: Number(m[2]) }
}
