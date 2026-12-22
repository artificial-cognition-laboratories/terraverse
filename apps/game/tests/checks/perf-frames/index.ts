// What a frame of the far view costs, over a fixed route, as `bun perf:frames`: the scenario (../lib/scenario.ts)
// of two legs from where the player stands, once the world and far view have settled: still at the horizon, then
// flown in a straight line at a fixed speed; every frame of each is kept.
// Read here: frame time p50/p90/p99, the main thread's far-view zones per frame (mean, p99), the
// far draws and triangles, and each GPU zone's time. Per phase a table, .output/perf/frames-<phase>.json,
// and keys (frames.still.frame.p99, frames.move.far.render.mean) appended to .output/perf/history.jsonl.
//   [CODE=TF28.dGVycmE] [SCREEN=2560x1440] [STILL=20] [MOVE=25] [SPEED=30] [CPUS=8] [GPU=gpu|soft] [BUILT=1] bun perf:frames
import { appendFileSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { displayKind } from "../lib/display"
import { build, revision, Scenario, screen, stats, type Column, type Phase } from "../lib/scenario"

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
const OVER = 24 // nodes over where the player stood
// zone name -> key part
const ZONES: Record<string, string> = {
    "Far view update": "far.update", "Far view render": "far.render", "Far view: land": "far.land", "Far view: place": "far.place",
    "Far view: choose": "far.choose", "Far view: want": "far.want", "Far view: roots": "far.roots", "Draw world": "draw.world",
}
const PHASES = ["still", "moving"] as const
const PHASE_KEY = { still: "still", moving: "move" } as const

type Result = { key: string, unit: string, ms: number }

await build(root)
const { commit, dirty } = await revision(root)
const run = await Scenario({
    name: "frames", root: root, code: opts.code, atlas: ATLAS, screen: opts.screen, display: opts.display, cpus: opts.cpus, settle: 240,
    legs: [
        // looking along +Z at the horizon, then flown along it
        { name: "still", at: [0, OVER, 0], hold: opts.still },
        { name: "moving", at: [0, OVER, 0], velocity: [0, 0, opts.speed], hold: opts.move },
    ],
})
const results: Result[] = []
for (const phase of PHASES) {
    const p = run.phases[phase]
    if (!p || p.frame_ms.length === 0) throw new Error(`the ${phase} phase kept no frames`)
    const rows = summarise(PHASE_KEY[phase], p)
    results.push(...rows.results)
    writeFileSync(join(run.out, `frames-${PHASE_KEY[phase]}.json`), JSON.stringify({ at: new Date().toISOString(), commit: commit, dirty: dirty, screen: `${opts.screen.w}x${opts.screen.h}`, code: opts.code,
        frames: p.frame_ms.length, results: rows.results }, null, 1))
    console.log(`\n${phase} (${p.frame_ms.length} frames)`)
    console.log(rows.table)
}
appendFileSync(join(run.out, "history.jsonl"), JSON.stringify({ at: new Date().toISOString(), commit: commit, dirty: dirty, results: results }) + "\n")
console.log(`\nwall ${run.wall.join(" s + ")} s; ${join(run.out, "frames-<still|move>.json")}, and appended to ${join(run.out, "history.jsonl")}`)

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
