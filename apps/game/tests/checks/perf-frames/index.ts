// What a frame of the far view costs, over fixed routes, as `bun perf:frames`: each place a scenario (../lib/scenario.ts)
// of two legs, once the world and far view have settled: still, then moving in a straight line at a fixed speed;
// every frame of each is kept. Two places: open ground (TF30 at the origin, the horizon all land) and a forest
// (the developer's Willow Steppe, where perf-1798055083 was taken: near trees and herbs over most of the screen).
// Read here: frame time p50/p90/p99, the main thread's far-view zones per frame (mean, p99), the GPU's zones' times
// and what each counted part drew (gputime's pipeline statistics). Per place and phase a table,
// .output/perf/frames-<place>-<phase>.json, and keys (frames.forest.still.frame.p99, frames.open.move.gpu.far-view.mean)
// appended to .output/perf/history.jsonl.
// SETTINGS="far_view_round = true; far_view_cull = false" tries the reference with those changed.
//   [PLACES=open,forest] [SETTINGS=…] [SCREEN=2560x1440] [STILL=20] [MOVE=25] [CPUS=8] [GPU=gpu|soft] [BUILT=1] bun perf:frames
import { appendFileSync, readFileSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { displayKind } from "../lib/display"
import { build, revision, Scenario, screen, stats, type Column, type Leg, type Phase } from "../lib/scenario"

const root = (await Bun.$`git rev-parse --show-toplevel`.text()).trim()
const env = process.env
const opts = {
    places: (env.PLACES ?? "open,forest").split(","),
    screen: screen(env.SCREEN ?? "2560x1440"),
    still: Number(env.STILL ?? 20),
    move: Number(env.MOVE ?? 25),
    cpus: env.CPUS ? Number(env.CPUS) : undefined,
    display: displayKind(env.GPU),
    settings: (env.SETTINGS ?? "").split(";").map(l => l.trim()).filter(l => l).map(l => l + "\n").join(""),
}
type Place = { code: string, atlas: string, window?: string, legs: (still: number, move: number) => Leg[] }
const OVER = 24 // nodes over where the player stood, in the open
const PLACES: Record<string, Place> = {
    // looking along +Z at the horizon from over the land, then flown along it at 30 nodes a second
    open: {
        code: "TF30.dGVycmE",
        // the atlas for TF30's size (16384 round), as check:terragen lays it
        atlas: "atlas-v2 radius=2607.5945876176133 segments=24 capLatitude=85 core=651.8986469044033 rounding=0.95 height=256",
        legs: (still, move) => [
            { name: "still", at: [0, OVER, 0], hold: still },
            { name: "moving", at: [0, OVER, 0], velocity: [0, 0, 30], hold: move },
        ],
    },
    // standing on the forest floor where the developer stood (players.sqlite, 2026-12-23 19:45), looking as they did,
    // then walked forward through it at 4 nodes a second
    forest: {
        code: "TF30.cDVicmF3Yjk.AwKAqoCAAWZAgICAgICAgICCVQ",
        atlas: "atlas-v2 radius=50000.116921749839 segments=24 capLatitude=85 core=12500.02923043746 rounding=0.94999999999999996 height=28000",
        // its grid as that world had laid it, so the place is the same place (a copy of its planet_window)
        window: readFileSync(join(import.meta.dir, "forest.window"), "utf8"),
        legs: (still, move) => [
            // (warmed there first: the world settles at its spawn, and the forest's land is made once the camera's there)
            { name: "still", at: [-15728, 32.9, 1015.3], relative: false, yaw: 256, pitch: 9, warm: 90, hold: still },
            { name: "moving", at: [-15728, 32.9, 1015.3], relative: false, yaw: 256, pitch: 9,
                velocity: [-4 * Math.sin(256 * Math.PI / 180), 0, 4 * Math.cos(256 * Math.PI / 180)], hold: move },
        ],
    },
}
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
const results: Result[] = []
let out = ""
for (const name of opts.places) {
    const place = PLACES[name]
    if (!place) throw new Error(`no place ${name}: ${Object.keys(PLACES).join(", ")}`)
    const run = await Scenario({
        name: `frames-${name}`, root: root, code: place.code, atlas: place.atlas, window: place.window, screen: opts.screen, display: opts.display,
        cpus: opts.cpus, settle: 240, settings: opts.settings, legs: place.legs(opts.still, opts.move),
    })
    out = run.out
    for (const phase of PHASES) {
        const p = run.phases[phase]
        if (!p || p.frame_ms.length === 0) throw new Error(`${name}'s ${phase} phase kept no frames`)
        const rows = summarise(`${name}.${PHASE_KEY[phase]}`, p)
        results.push(...rows.results)
        writeFileSync(join(run.out, `frames-${name}-${PHASE_KEY[phase]}.json`), JSON.stringify({ at: new Date().toISOString(), commit: commit,
            dirty: dirty, screen: `${opts.screen.w}x${opts.screen.h}`, code: place.code, frames: p.frame_ms.length, results: rows.results }, null, 1))
        console.log(`\n${name}, ${phase} (${p.frame_ms.length} frames)`)
        console.log(rows.table)
    }
}
appendFileSync(join(out, "history.jsonl"), JSON.stringify({ at: new Date().toISOString(), commit: commit, dirty: dirty, results: results }) + "\n")
console.log(`\n.output/perf/frames-<place>-<still|move>.json, and appended to ${join(out, "history.jsonl")}`)

/** "Draws: Far view [#]" -> "draws.far-view" */
function slug(name: string): string {
    return name.toLowerCase().replace(/ \[[^\]]*\]$/, "").replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "")
}

function summarise(phase: string, p: Phase) {
    const results: Result[] = []
    const lines: string[] = []
    const row = (label: string, s: ReturnType<typeof stats>, unit: string) =>
        lines.push(`${label.padEnd(30)} mean ${s.mean.toFixed(3).padStart(8)}  p50 ${s.p50.toFixed(3).padStart(8)}  p90 ${s.p90.toFixed(3).padStart(8)}  p99 ${s.p99.toFixed(3).padStart(8)} ${unit}`)
    const add = (key: string, unit: string, column: Column, p99 = true) => {
        const s = stats(column)
        results.push({ key: `frames.${phase}.${key}.mean`, unit: unit, ms: s.mean })
        if (p99) results.push({ key: `frames.${phase}.${key}.p99`, unit: unit, ms: s.p99 })
        return s
    }
    const f = stats(p.frame_ms)
    for (const q of ["p50", "p90", "p99", "mean"] as const) results.push({ key: `frames.${phase}.frame.${q}`, unit: "ms", ms: f[q] })
    row("frame", f, "ms")
    for (const [zone, key] of Object.entries(ZONES)) {
        const col = p.zones[zone]
        if (col) row(zone, add(key, "ms", col), "ms")
        else lines.push(`${zone.padEnd(30)} (never ran)`)
    }
    for (const [name, col] of Object.entries(p.counters)) {
        if (name.startsWith("GPU: ")) add(`gpu.${slug(name.slice(5))}`, "ms", col.map(v => v / 1000))
        else if (/^(Draws|Triangles|Vertices|Vertices shaded|Triangles submitted|Triangles to the clipper|Triangles in view|Fragments shaded|Samples passed depth|Screen): |^Far view: triangles asked/.test(name))
            add(slug(name), "#", col, false)
    }
    const gpu = p.counters["GPU: frame"]
    if (gpu) row("GPU: frame", stats(gpu.map(v => v / 1000)), "ms")
    // each counted part (gputime's Count::Pipeline): its time, what it drew, and what of that showed (medians)
    const med = (name: string) => { const c = p.counters[name]; return c && c.length ? stats(c).p50 : 0 }
    const parts = Object.keys(p.counters).filter(n => n.startsWith("Samples passed depth: ")).map(n => n.slice(22))
    lines.push("")
    lines.push(`${"part (medians)".padEnd(22)}${"GPU ms".padStart(8)}${"tri sub".padStart(10)}${"tri view".padStart(10)}${"frags".padStart(10)}${"samples".padStart(10)}${"tri/smp".padStart(9)}${"frag/smp".padStart(9)}`)
    const m = (n: number) => n >= 1e6 ? `${(n / 1e6).toFixed(2)}M` : n >= 1e3 ? `${(n / 1e3).toFixed(0)}k` : n.toFixed(0)
    for (const part of parts.toSorted((a, b) => med(`GPU: ${b}`) - med(`GPU: ${a}`))) {
        const smp = med(`Samples passed depth: ${part}`), view = med(`Triangles in view: ${part}`), frags = med(`Fragments shaded: ${part}`)
        if (!smp && !view) continue
        lines.push(`${part.padEnd(22)}${(med(`GPU: ${part}`) / 1000).toFixed(2).padStart(8)}${m(med(`Triangles submitted: ${part}`)).padStart(10)}${m(view).padStart(10)}`
            + `${m(frags).padStart(10)}${m(smp).padStart(10)}${(smp ? view / smp : 0).toFixed(2).padStart(9)}${(smp ? frags / smp : 0).toFixed(2).padStart(9)}`)
    }
    const asked = ["boxes", "smooth", "crowns"].map(k => `${k} ${m(med(`Far view: triangles asked, ${k}`))}`).join(", ")
    lines.push(`far view asked (before the GPU's cull): ${asked}; screen ${m(med("Screen: pixels"))} pixels`)
    const faces = ["tops", "walls", "skirts"].map(k => `${k} ${m(med(`Far view: faces, ${k}`))}`).join(", ")
    lines.push(`far view's whole tiles' faces (a quad each): ${faces}`)
    return { results: results, table: lines.join("\n") }
}
