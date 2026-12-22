// What the ground march costs (client/render/map/march), as `bun perf:march`: the scenario (../lib/scenario.ts) of
// fixed views in hilly land (the developer's Quiet Peaks, where it was measured at 14.8 ms, 2026-12-21), each held
// still. Per view: the march's GPU time (and the frame's), and its census (march::Census): pixels, hits, misses and
// steps, counted by the shader. The counts don't move with the GPU's clocks: within a run they're exact, frame to
// frame. Run to run the land itself differs a little (live weather's snow, creatures, the order blocks were meshed
// in: up to 3%, 12% at the feet, 2026-12-21), so a count's held within COUNT_SLACK of its pin in
// tests/benchmarks/march.json; the time, which moves with the GPU's clocks (2x between runs seen), is held to its
// headroom only with STRICT_TIME=1.
//   [SCREEN=2560x1440] [GPU=gpu|soft] [BUILT=1] [STRICT_TIME=1] bun perf:march [--update] [--allow-regression "<why>"]
//   --update: pin what was measured: a count that fell, a time under its budget less its headroom. A count that rose
//   is refused unless --allow-regression says why (the commit carries it).
import { appendFileSync, existsSync, readFileSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { displayKind } from "../lib/display"
import { build, revision, Scenario, screen, stats, type Leg, type Phase } from "../lib/scenario"

const root = (await Bun.$`git rev-parse --show-toplevel`.text()).trim()
const env = process.env
const args = parseArgs(process.argv.slice(2))
const SCREEN = screen(env.SCREEN ?? "2560x1440")
// Quiet Peaks: its code and atlas (its map_meta.txt), and where its developer stood (feet, nodes) and looked
const CODE = "TF30.c2V1enF3c2o.AwKAqoCAAWZAgICAgICAgICCVQ"
const ATLAS = "atlas-v2 radius=50000.116921749839 segments=24 capLatitude=85 core=12500.02923043746 rounding=0.94999999999999996 height=28000"
const STOOD: [number, number, number] = [-23879.83, 21.54, -30504.99]
const YAW = 208.2, PITCH = 27.45
const HEADROOM_MS = 0.25
const COUNT_SLACK = 0.02 // run to run on the kept world, under 1% (2026-12-22): a real change to the march is tens of percent
const budgetsFile = join(root, "apps/game/tests/benchmarks/march.json")

// Each a case the march is slow in, all from one place (the land there made once, in the first's warm-up)
const VIEWS: { name: string, why: string, leg: Omit<Leg, "name"> }[] = [
    { name: "stood", why: "as it was measured: 27° down the hill", leg: { at: STOOD, yaw: YAW, pitch: PITCH } },
    { name: "level", why: "at the horizon over the hills: rays that graze them, and misses", leg: { at: STOOD, yaw: YAW, pitch: 0 } },
    { name: "down", why: "the ground at the feet: the finest level, close", leg: { at: STOOD, yaw: YAW, pitch: 60 } },
    { name: "across", why: "turned along the slope", leg: { at: STOOD, yaw: YAW - 90, pitch: 10 } },
    { name: "above", why: "40 nodes up, across the hills: boxes seen from over them", leg: { at: [STOOD[0], STOOD[1] + 40, STOOD[2]], yaw: YAW, pitch: 15 } },
]
const COUNTS = {
    fragments: "Ground march census: fragments", outside: "Ground march census: outside the box", hit: "Ground march census: hit",
    missed: "Ground march census: missed", steps: "Ground march census: steps", skips: "Ground march census: nodes passed over",
    blocks: "Ground march: blocks drawn",
} as const

type Budget = { count?: number, ms?: number }
type Result = { key: string, unit: string, ms: number, count?: number }

await build(root)
const { commit, dirty } = await revision(root)
const run = await Scenario({
    // (one pass: each view waits for its own near land, all the census sees; the far view needn't be done)
    // (a kept world: its first run makes the land, later ones open it made; each view waits for the near land, a
    // few seconds, then holds 3)
    name: "march", root: root, code: CODE, atlas: ATLAS, screen: SCREEN, display: displayKind(env.GPU), settle: 60, warmUp: false,
    nearOnly: true, legs: VIEWS.map(v => ({ name: v.name, relative: false, hold: 3, census: 3, warm: 20, near_only: true, ...v.leg })),
})

const results: Result[] = []
const lines: string[] = []
for (const view of VIEWS) {
    const held = run.phases[view.name], census = run.phases[`${view.name}.census`]
    if (!held || held.frame_ms.length === 0) throw new Error(`the ${view.name} view kept no frames`)
    if (!census || census.frame_ms.length === 0) throw new Error(`the ${view.name} view kept no census frames`)
    const gpu = (name: string) => stats((held.counters[name] ?? [0]).map(v => v / 1000)).p50
    const march = gpu("GPU: Map: ground marched"), frame = gpu("GPU: frame")
    results.push({ key: `march.${view.name}.gpu`, unit: "ms", ms: march }, { key: `march.${view.name}.gpu-frame`, unit: "ms", ms: frame })
    const counts = last(census)
    for (const [k, v] of Object.entries(counts)) results.push({ key: `march.${view.name}.${k}`, unit: "#", ms: 0, count: v })
    const per = counts.fragments > 0 ? counts.steps / counts.fragments : 0
    if (!held.settled) console.warn(`  ${view.name}: its land hadn't settled when it was measured (counts may move run to run)`)
    lines.push(`${view.name.padEnd(7)} ${String(held.frame_ms.length).padStart(4)} frames${held.settled ? "" : " (unsettled)"}  march ${march.toFixed(2).padStart(6)} ms (frame ${frame.toFixed(2).padStart(6)} ms GPU, ${stats(held.frame_ms).p50.toFixed(2)} ms)  `
        + `${fmt(counts.fragments)} px · ${pct(counts.outside, counts.fragments)} outside · ${pct(counts.missed, counts.fragments)} missed · `
        + `${fmt(counts.steps)} steps (${per.toFixed(1)} a px, ${pct(counts.skips, counts.steps)} skips) · ${counts.blocks} blocks   ${view.why}`)
}
console.log(`\n${CODE} at ${SCREEN.w}x${SCREEN.h}, the march (GPU, median of the held frames) and its census:`)
console.log(lines.join("\n"))
appendFileSync(join(run.out, "history.jsonl"), JSON.stringify({ at: new Date().toISOString(), commit: commit, dirty: dirty,
    results: results.map(r => ({ key: r.key, unit: r.unit, ms: r.count ?? r.ms })) }) + "\n")

const budgets: Record<string, Budget> = existsSync(budgetsFile) ? JSON.parse(readFileSync(budgetsFile, "utf8")) : {}
const verdict = judge(results, budgets)
console.log(verdict.lines.length ? `\n${verdict.lines.join("\n")}` : "\nevery count as pinned, every time within its budget")
if (args.update) {
    const said = pin(results, budgets, args.regression)
    console.log(said.length ? `\nmarch.json:\n  ${said.join("\n  ")}` : "\nmarch.json: nothing to pin")
} else if (verdict.failed) {
    console.error(`\nperf:march: ${verdict.failed} over (a count that rose is more work: find why, or pin it with --update --allow-regression "<why>")`)
    process.exit(1)
}
console.log(`\nwall ${run.wall.join(" s + ")} s; appended to ${join(run.out, "history.jsonl")}`)

// The census frames' last: the first may have compiled the census's shader, all count the same view
function last(p: Phase) {
    const at = (name: string) => { const c = p.counters[name]; return c && c.length ? c[c.length - 1]! : 0 }
    return Object.fromEntries(Object.entries(COUNTS).map(([k, name]) => [k, at(name)])) as Record<keyof typeof COUNTS, number>
}

// A count is held within COUNT_SLACK of its pin; a time to its budget, failing only when STRICT_TIME
function judge(results: Result[], budgets: Record<string, Budget>) {
    const out: string[] = []
    let failed = 0
    for (const r of results) {
        const b = budgets[r.key]
        if (!b) { out.push(`  new   ${r.key}: ${r.count ?? r.ms.toFixed(3)} (no budget: --update pins it)`); continue }
        if (r.count !== undefined && b.count !== undefined && Math.abs(r.count - b.count) > COUNT_SLACK * Math.max(b.count, 1)) {
            const rose = r.count > b.count
            if (rose) failed++
            out.push(`  ${rose ? "OVER " : "fewer"} ${r.key}: ${b.count} → ${r.count} (${signed(r.count / Math.max(b.count, 1) - 1)})${rose ? "" : ": --update pins it"}`)
        }
        if (r.count === undefined && b.ms !== undefined && r.ms > b.ms) {
            if (env.STRICT_TIME) failed++
            out.push(`  slow  ${r.key}: ${r.ms.toFixed(3)} ms over its ${b.ms} ms${env.STRICT_TIME ? "" : " (time isn't held: STRICT_TIME=1 holds it)"}`)
        }
    }
    return { lines: out, failed: failed }
}

// Counts pinned as they are when they fell or are new (rose: only with a reason); times tightened to what was measured
// and its headroom, never loosened without one
function pin(results: Result[], budgets: Record<string, Budget>, regression: string | null) {
    const next = { ...budgets }, said: string[] = []
    for (const r of results) {
        const was = budgets[r.key] ?? {}
        const now: Budget = { ...was }
        if (r.count !== undefined) {
            if (was.count !== undefined && r.count > was.count * (1 + COUNT_SLACK) && regression === null) { said.push(`${r.key}: kept at ${was.count} (rose to ${r.count}: --allow-regression)`); continue }
            // (within the slack, a pin stays put: run-to-run wander isn't a change)
            if (was.count === undefined || Math.abs(r.count - was.count) > COUNT_SLACK * Math.max(was.count, 1)) now.count = r.count
        } else {
            const ms = Number((r.ms * (1 + HEADROOM_MS)).toPrecision(3))
            if (was.ms === undefined || ms < was.ms || regression !== null) now.ms = ms
        }
        if (JSON.stringify(now) !== JSON.stringify(was)) said.push(`${r.key}: ${JSON.stringify(was)} → ${JSON.stringify(now)}`)
        next[r.key] = now
    }
    const sorted = Object.fromEntries(Object.entries(next).sort(([a], [b]) => a.localeCompare(b)))
    writeFileSync(budgetsFile, `${JSON.stringify(sorted, null, "\t")}\n`)
    if (regression !== null) said.push(`(allowed: ${regression})`)
    return said
}

function parseArgs(argv: string[]) {
    let update = false, regression: string | null = null
    for (let i = 0; i < argv.length; i++) {
        if (argv[i] === "--update") update = true
        else if (argv[i] === "--allow-regression") {
            regression = argv[++i] ?? ""
            if (!regression.trim()) throw new Error("perf:march: --allow-regression needs a reason")
        } else throw new Error(`perf:march: unknown argument ${argv[i]}`)
    }
    if (regression !== null && !update) throw new Error("perf:march: --allow-regression goes with --update")
    return { update: update, regression: regression }
}

function fmt(n: number) { return n >= 1e6 ? `${(n / 1e6).toFixed(2)}M` : n >= 1e3 ? `${(n / 1e3).toFixed(1)}k` : `${n}` }
function pct(a: number, b: number) { return b > 0 ? `${Math.round((a / b) * 100)}%` : "-" }
function signed(x: number) { return `${x >= 0 ? "+" : ""}${(x * 100).toFixed(1)}%` }
