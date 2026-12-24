// How long a world takes to be there, and what it's waiting on: a local game started
// straight into a world (--go), twice: cold (a new home, so nothing kept: Chromium's cache,
// the far view's tiles) then warm (the same again). The engine's `perf_boot` watches it
// (client/app/boot/watch.h): each start-up step's span, the join, the land round the
// player arriving and meshed, and the far view filled to the horizon; then it ends the game
// and writes the report. Each mod's load comes from the engine's log. As `bun perf:boot`.
// Each run's a line in .output/perf/boot.jsonl, shown beside the last like it.
//   [CODE=TF30.dGVycmE] [WORLD=<a world folder, copied>] [RUNS="cold warm"] [SCREEN=1280x720]
//   [LIMIT=240] [CPUS=8] [GPU=gpu|soft] [BUILT=1] [WRAP="perf record -g -o f.data"] bun perf:boot
// WRAP: a command the engine runs under (a profiler: attaching to it is refused where ptrace is scoped)
// Runs on a display of its own, never the desktop's (lib/display.ts): a headless sway drawn by
// the GPU, or with GPU=soft Xvfb, drawn on the CPU (frames ten times dearer: what waits on
// frames waits longer).
import { appendFileSync, cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { basename, join } from "node:path"
import { Display, displayKind } from "../lib/display"
import { Table, type Run } from "./table"

const root = (await Bun.$`git rev-parse --show-toplevel`.text()).trim()
const env = process.env
const opts = {
    code: env.CODE ?? "TF30.dGVycmE",
    world: env.WORLD,
    runs: (env.RUNS ?? "cold warm").split(/\s+/).filter(r => r),
    screen: screen(env.SCREEN ?? "1280x720"),
    limit: Number(env.LIMIT ?? 240),
    cpus: cores(env.CPUS),
    display: displayKind(env.GPU),
}
// the atlas for TF30's size (16384 round), as check:terragen lays it
const ATLAS = "atlas-v2 radius=2607.5945876176133 segments=24 capLatitude=85 core=651.8986469044033 rounding=0.95 height=256"

for (const run of opts.runs)
    if (run !== "cold" && run !== "warm") throw new Error(`RUNS are cold and warm, not "${run}"`)

const out = join(root, ".output/perf")
const log = join(out, "boot.jsonl")
mkdirSync(out, { recursive: true })

if (!env.BUILT) {
    console.log("== building the engine and terra, and staging")
    await Bun.$`bash ${root}/apps/game/scripts/build.sh -j${navigator.hardwareConcurrency}`.quiet()
    await Bun.$`bun run build`.cwd(join(root, "apps/cli")).quiet()
    await Bun.$`bash ${root}/apps/game/scripts/stage-runtime.sh`.quiet()
}

const rev = (await Bun.$`git -C ${root} rev-parse --short HEAD`.text()).trim()
const dirty = (await Bun.$`git -C ${root} status --porcelain -- apps/game/src apps/game/library apps/cli/src registry/mods`.text()).trim() !== ""
const home = mkdtempSync(join(tmpdir(), "boot-perf-"))
// its own copy of the engine, beside the real one (the share and terra are found from there):
// another build relinking .output/bin/terraverse mid-run can't stop it, and both runs are one build
const engine = join(root, `.output/bin/.boot-${process.pid}`)
cpSync(join(root, ".output/bin/terraverse"), engine)
const world = join(home, "world")
const label = opts.world ? `world ${basename(opts.world)}` : opts.code
const display = await Display({ kind: opts.display, screen: opts.screen })
try {
    if (opts.world) {
        // a copy: the run saves into it, and the player's own stays as it was
        cpSync(opts.world, world, { recursive: true })
        rmSync(join(world, "world.lock"), { force: true })
    } else {
        mkdirSync(world, { recursive: true })
        writeFileSync(join(world, "world.mt"), "gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n")
        writeFileSync(join(world, "map_meta.txt"), `mg_name = terra\nmgterra_code = ${opts.code}\nseed = 1\nplanet_atlas = ${ATLAS}\n[end_of_params]\n`)
    }
    for (const run of opts.runs) {
        const report = join(home, `${run}.json`)
        const conf = join(home, "boot.conf")
        writeFileSync(conf, `screen_w = ${opts.screen.w}\nscreen_h = ${opts.screen.h}\nfullscreen = false\nperf_boot = ${report}\nperf_boot_limit = ${opts.limit}\n`)
        console.log(`\n== ${run}: ${label}${opts.world ? "" : run === "cold" ? ", a new world" : ", made already"}${opts.cpus ? `, ${opts.cpus} cores` : ""}, drawn ${display.kind === "gpu" ? "by the GPU" : "in software (Xvfb)"}`)
        const args = [engine, "--config", conf, "--go", "--info", "--world", world, "--gameid", "terraverse"]
        const wrapped = env.WRAP ? [...env.WRAP.split(/\s+/).filter(w => w), ...args] : args
        const pinned = opts.cpus ? ["taskset", "-c", `0-${opts.cpus - 1}`, ...wrapped] : wrapped
        // cold: a new home (the far view's kept tiles, Chromium's cache); warm: that one again
        if (run === "cold") rmSync(join(home, "home"), { recursive: true, force: true })
        const load = Number(readFileSync("/proc/loadavg", "utf8").split(" ")[0])
        const started = performance.now()
        const done = Bun.spawnSync(display.command(pinned), {
            env: display.env({ ...env, TERRAVERSE_HOME: join(home, "home") }),
            stdout: "pipe", stderr: "pipe", timeout: (opts.limit + 120) * 1000,
        })
        const wall = performance.now() - started
        const said = done.stdout.toString() + done.stderr.toString()
        writeFileSync(join(out, `boot-${run}.txt`), said)
        if (!existsSync(report)) {
            console.error(said.split("\n").slice(-30).join("\n"))
            throw new Error(`the game wrote no report (${run}, exit ${done.exitCode}); its log: ${join(out, `boot-${run}.txt`)}`)
        }
        cpSync(report, join(out, `boot-${run}.json`))
        const line: Run = { when: new Date().toISOString(), rev: rev, dirty: dirty, label: label, run: run, screen: `${opts.screen.w}x${opts.screen.h}`,
            pinned: opts.cpus ?? null, display: display.kind, wall: Math.round(wall), load: load, ...read(JSON.parse(readFileSync(report, "utf8")), said) }
        const last = previous(line)
        appendFileSync(log, JSON.stringify(line) + "\n")
        console.log(Table({ run: line, last: last }).text())
    }
    console.log(`\nreports: ${join(out, "boot-<run>.json")}, the game's log beside each; every run: ${log}`)
} finally {
    display.stop()
    rmSync(home, { recursive: true, force: true })
    rmSync(engine, { force: true })
}

// The report, and each mod's load out of the engine's log (the sidecar's lines: runtime/loader.ts)
function read(report: Report, said: string) {
    const mods: { what: string, ms: number }[] = []
    for (const m of said.matchAll(/mods: (?:\[([^\]]+)\] loaded|(runtime up|content sealed)) in (\d+) ms/g))
        mods.push({ what: m[1] ?? m[2]!, ms: Number(m[3]) })
    const at = (what: string) => report.join.find(e => e.what === what)?.at ?? null
    return {
        settled: report.settled,
        marks: report.marks.map(m => ({ what: m.what, start: round(m.start), ms: round(m.end - m.start) })),
        mods: mods,
        milestones: {
            "in the world": at("In the world"),
            "near: first drawn": report.near.first,
            "near: settled (in range, meshed)": report.near.settled,
            "far: first drawn": report.far.first,
            "far: to the horizon": report.far.settled,
        },
        blocks: report.near.blocks,
        left: report.near.left,
        tiles: report.far.tiles,
    }
}

type Report = {
    settled: boolean
    marks: { what: string, start: number, end: number }[]
    join: { what: string, at: number }[]
    near: { first: number | null, settled: number | null, blocks: number, left: { decode: number, mesh: number } }
    far: { first: number | null, settled: number | null, tiles: number }
}

function round(ms: number) {
    return Math.round(ms * 10) / 10
}

// The last run like this one: the same world, run, screen and cores
function previous(run: Run): Run | undefined {
    if (!existsSync(log)) return undefined
    const lines = readFileSync(log, "utf8").trim().split("\n").filter(l => l)
    for (const l of lines.reverse()) {
        const was = JSON.parse(l) as Run
        // (runs from before the display was chosen were all Xvfb's)
        if (was.label === run.label && was.run === run.run && was.screen === run.screen && was.pinned === run.pinned
            && (was.display ?? "soft") === run.display) return was
    }
    return undefined
}

function screen(given: string) {
    const m = given.match(/^(\d+)x(\d+)$/)
    if (!m) throw new Error(`SCREEN is width x height (SCREEN=1280x720), not "${given}"`)
    return { w: Number(m[1]), h: Number(m[2]) }
}

// CPUS is a count of cores; anything else would silently run unpinned
function cores(given: string | undefined) {
    if (given === undefined) return undefined
    if (!/^[1-9][0-9]*$/.test(given)) throw new Error(`CPUS is a count of cores (CPUS=4), not "${given}"`)
    return Number(given)
}
