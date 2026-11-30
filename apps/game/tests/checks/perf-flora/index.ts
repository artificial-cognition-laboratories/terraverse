// What drawing vegetation costs: a local game of a fixed world, the camera held while
// the world round spawn loads, then flown in a circle through its woods (the engine's
// `perf_flight`, views/game/flight), and the frames' report it writes read back, as
// `bun perf:flora`. Each run's a line in .output/perf/flora.jsonl, shown beside the
// last like it.
//   [CODE=TF25.dGVycmE] [CPUS=8] bun perf:flora
import { appendFileSync, cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"

const root = (await Bun.$`git rev-parse --show-toplevel`.text()).trim()
const env = process.env
const opts = {
    // the default size; its spawn stands in woods
    code: env.CODE ?? "TF25.dGVycmE",
    cpus: cores(env.CPUS),
}
// the atlas for TF25's size (16384 round), as check:terragen lays it
const ATLAS = "atlas-v2 radius=2607.5945876176133 segments=24 capLatitude=85 core=651.8986469044033 rounding=0.95 height=256"
// the plants' own zones and counters, beside the frame
const ZONES = ["Plants render", "Plants scan", "Plants update", "Plants bend", "Draw world", "Client: receive"]

function cores(given: string | undefined) {
    if (given === undefined) return undefined
    if (!/^[1-9][0-9]*$/.test(given)) throw new Error(`CPUS is a count of cores (CPUS=4), not "${given}"`)
    return Number(given)
}

const out = join(root, ".output/perf")
const log = join(out, "flora.jsonl")
mkdirSync(out, { recursive: true })
const home = mkdtempSync(join(tmpdir(), "flora-perf-"))
const world = join(home, "world")
const traces = join(home, "traces")
mkdirSync(world, { recursive: true })
writeFileSync(join(world, "world.mt"), "gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n")
writeFileSync(join(world, "map_meta.txt"), `mg_name = terra\nmgterra_code = ${opts.code}\nseed = 1\nplanet_atlas = ${ATLAS}\n[end_of_params]\n`)
const shots = join(out, "flora-shots")
rmSync(shots, { recursive: true, force: true })
mkdirSync(shots, { recursive: true })
const conf = join(home, "flora.conf")
writeFileSync(conf, `screen_w = 1280\nscreen_h = 720\nfullscreen = false\nvsync = false\nfps_max = 1000\nperf_flight = ${traces}\nscreenshot_path = ${shots}\n`)
const rev = (await Bun.$`git -C ${root} rev-parse --short HEAD`.text()).trim()
const dirty = (await Bun.$`git -C ${root} status --porcelain -- apps/game/src apps/game/library`.text()).trim() !== ""

try {
    const args = [join(root, ".output/bin/terraverse"), "--config", conf, "--go", "--world", world, "--gameid", "terraverse"]
    const pinned = opts.cpus ? ["taskset", "-c", `0-${opts.cpus - 1}`, ...args] : args
    console.log(`== flying ${opts.code}${opts.cpus ? `, ${opts.cpus} cores` : ""} (about 80 s)`)
    const run = Bun.spawnSync(pinned, { env: { ...env, TERRAVERSE_HOME: join(home, "home") }, stdout: "pipe", stderr: "pipe", timeout: 240_000 })
    writeFileSync(join(out, "flora-last.txt"), run.stderr.toString())
    const reports = existsSync(traces) ? readdirSync(traces) : []
    if (reports.length !== 1) {
        console.error(run.stderr.toString().split("\n").slice(-30).join("\n"))
        throw new Error(`the flight wrote no report (exit ${run.exitCode})`)
    }
    // the whole report kept, for grep and Perfetto: the last run's only
    const kept = join(out, "flora-report")
    rmSync(kept, { recursive: true, force: true })
    cpSync(join(traces, reports[0]), kept, { recursive: true })
    console.log(`   report: ${kept}\n   pictures: ${shots}`)
    const summary = readFileSync(join(kept, "summary.md"), "utf8")
    const line = { when: new Date().toISOString(), rev: rev, dirty: dirty, code: opts.code, pinned: opts.cpus ?? null, ...read(summary) }
    const last = previous(line)
    appendFileSync(log, JSON.stringify(line) + "\n")
    show(line, last)
    if (!line.zones["Plants render"]) throw new Error("no plants were drawn: the flight saw no woods (another CODE?)")
} finally {
    rmSync(home, { recursive: true, force: true })
}

type Zone = { p50: number, p95: number, max: number }
// The frame times and the plants' zones, out of the report's summary
function read(summary: string) {
    const frames = summary.match(/FRAMES p50 ([\d.]+) ms · p95 ([\d.]+) ms · max ([\d.]+) ms · fps ([\d.]+)/)
    if (!frames) throw new Error("the report has no FRAMES line")
    const zones: Record<string, Zone> = {}
    for (const name of ZONES) {
        const z = summary.match(new RegExp(`ZONE \\[Main\\] ${name}: total [\\d.]+ ms · n \\d+ · p50 ([\\d.]+) ms · p95 ([\\d.]+) ms · max ([\\d.]+) ms`))
        if (z) zones[name] = { p50: Number(z[1]), p95: Number(z[2]), max: Number(z[3]) }
    }
    const hitches = (summary.match(/^- HITCH /gm) ?? []).length
    return { frame: { p50: Number(frames[1]), p95: Number(frames[2]), max: Number(frames[3]) }, fps: Number(frames[4]), hitches: hitches, zones: zones }
}

function show(now: ReturnType<typeof read> & Record<string, unknown>, last: (ReturnType<typeof read> & Record<string, unknown>) | undefined) {
    const was = (v: number | undefined) => (v === undefined ? "" : `   (was ${v})`)
    console.log(`fps ${now.fps}${was(last?.fps)}   hitches ${now.hitches}${was(last?.hitches)}`)
    const row = (name: string, z: Zone | undefined, l: Zone | undefined) =>
        console.log(`${name.padEnd(16)} p50 ${z ? z.p50.toFixed(2) : "-"}  p95 ${z ? z.p95.toFixed(2) : "-"}  max ${z ? z.max.toFixed(1) : "-"} ms${l ? `   (was ${l.p50} / ${l.p95} / ${l.max})` : ""}`)
    row("frame", now.frame, last?.frame)
    for (const name of ZONES) row(name, now.zones[name], last?.zones[name])
}

// The last run like this one: the same world and cores
function previous(run: Record<string, unknown>) {
    if (!existsSync(log)) return undefined
    const lines = readFileSync(log, "utf8").trim().split("\n").filter(l => l)
    for (const l of lines.reverse()) {
        const was = JSON.parse(l)
        if (was.code === run.code && was.pinned === run.pinned) return was
    }
    return undefined
}
