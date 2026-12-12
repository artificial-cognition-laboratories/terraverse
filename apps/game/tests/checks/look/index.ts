// The look, pictured: a local game of a fixed world, the player held where it stands while the
// land round it loads, then turned to a few fixed views, a picture of each (the engine's
// `look_shots`, views/game/shots), once for each time of day, the clock stopped. As
// `bun shots:look [label]`: the pictures go to .output/look/<label>/ (default "now"), and a sheet
// of every view by time beside the same of BASE (default "before") when it's there, for judging a
// change to the light by eye.
//   [CODE=TF27.dGVycmE] [ATLAS="atlas-v2 ..." (another size's: as its world's map_meta.txt has it)] [META="chunksize = 2; ..." (more of map_meta.txt)] [WORLD=<a world's copy> (its player as it stood)] [TIMES="4500 9000 13000"] [SETTLE=20] [SCREEN=1280x720] [BASE=before]
//   [HOLD=4 (s a view, measured)] [VIEWS="yaw pitch, ..."] [FRAMES=n WALK=nodes/s TURN=deg/s EVERY=frames a picture (2)] [CAMERA=third] [OVER=6] [CONF="key = value; ..."] [GPU=gpu|soft] [BUILT=1] bun shots:look [label]   (CONF: settings of its own, e.g. a feature off)
// Runs on a display of its own, never the desktop's (lib/display.ts).
import { cpSync, existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { Display, displayKind } from "../lib/display"

const root = (await Bun.$`git rev-parse --show-toplevel`.text()).trim()
const env = process.env
const opts = {
    label: process.argv[2] ?? "now",
    base: env.BASE ?? "before",
    // the default size; its spawn stands at a wood's edge
    code: env.CODE ?? "TF27.dGVycmE",
    // the engine's time of day (0..24000) at the start, held: dawn, morning, noon, evening at spawn
    times: (env.TIMES ?? "4500 9000 13000").split(/\s+/).filter(t => t).map(time),
    settle: Number(env.SETTLE ?? 20),
    hold: Number(env.HOLD ?? 4), // s on each view: its frames are what the perf report measures
    screen: screen(env.SCREEN ?? "1280x720"),
    display: displayKind(env.GPU),
}
// the atlas for TF27's size (16384 round), as check:terragen lays it
const ATLAS = env.ATLAS ?? "atlas-v2 radius=2607.5945876176133 segments=24 capLatitude=85 core=651.8986469044033 rounding=0.95 height=256"
// views/game/shots: Shots::Opts::views, five unless VIEWS="yaw pitch, ..." says (degrees); CAMERA=third from behind
// the player, OVER=n nodes it's held over where it stood (6; 0 for the figure on the ground)
// FRAMES=n: moving instead, from the first view, WALK nodes/s along it and TURN degrees/s, a picture every EVERY frames
const VIEWS = env.FRAMES ? Number(env.FRAMES) : env.VIEWS ? env.VIEWS.split(",").length : 5

const look = join(root, ".output/look")
const out = join(look, opts.label)
rmSync(out, { recursive: true, force: true })
mkdirSync(out, { recursive: true })

if (!env.BUILT) {
    console.log("== building the engine, and staging")
    await Bun.$`bash ${root}/apps/game/scripts/build.sh -j${navigator.hardwareConcurrency}`.quiet()
    await Bun.$`bash ${root}/apps/game/scripts/stage-runtime.sh`.quiet()
}

const home = mkdtempSync(join(tmpdir(), "look-"))
// its own copy of the engine: another build relinking .output/bin/terraverse mid-run can't stop it
const engine = join(root, `.output/bin/.look-${process.pid}`)
cpSync(join(root, ".output/bin/terraverse"), engine)
const world = join(home, "world")
mkdirSync(world, { recursive: true })
// WORLD=<dir>: a copy of a world (its map, its atlas window, where its player stood: never the world itself)
if (env.WORLD)
    for (const f of readdirSync(env.WORLD))
        if (f !== "world.lock")
            cpSync(join(env.WORLD, f), join(world, f), { recursive: true })
else
    writeFileSync(join(world, "world.mt"), "gameid = terraverse\nbackend = sqlite3\nplayer_backend = sqlite3\n")
if (!env.WORLD) writeFileSync(join(world, "map_meta.txt"), `mg_name = terra\nmgterra_code = ${opts.code}\nseed = 1\nplanet_atlas = ${ATLAS}\n${(env.META ?? "").split(";").map(l => l.trim()).filter(l => l).map(l => l + "\n").join("")}[end_of_params]\n`)
const display = await Display({ kind: opts.display, screen: opts.screen })
try {
    for (const t of opts.times) {
        const shots = join(home, `shots-${t}`)
        mkdirSync(shots)
        // the clock starts again each run (it's kept in env_meta.txt), stopped
        rmSync(join(world, "env_meta.txt"), { force: true })
        // and the player stands where it first stood (it's kept where it was held, lifted)
        if (env.WORLD)
            cpSync(join(env.WORLD, "players.sqlite"), join(world, "players.sqlite"))
        else
            rmSync(join(world, "players.sqlite"), { force: true })
        const conf = join(home, "look.conf")
        writeFileSync(conf, [
            `screen_w = ${opts.screen.w}`, `screen_h = ${opts.screen.h}`, "fullscreen = false",
            `look_shots = ${opts.settle}`, `screenshot_path = ${shots}`, `look_report = ${join(home, `report-${t}`)}`, `look_hold = ${opts.hold}`,
            ...(env.VIEWS ? [`look_views = ${env.VIEWS}`] : []), ...(env.CAMERA ? [`look_camera = ${env.CAMERA}`] : []),
            ...(env.OVER ? [`look_over = ${env.OVER}`] : []),
            ...(env.FRAMES ? [`look_frames = ${env.FRAMES}`, `look_walk = ${env.WALK ?? 0}`, `look_turn = ${env.TURN ?? 0}`, `look_every = ${env.EVERY ?? 2}`] : []),
            `world_start_time = ${t}`, "time_speed = 0", ...(env.CONF ?? "").split(";").map(l => l.trim()).filter(l => l), "",
        ].join("\n"))
        console.log(`== ${opts.code} at ${t} (about ${Math.round(opts.settle + 15)} s)`)
        const run = Bun.spawnSync(display.command([engine, "--config", conf, "--go", "--world", world, "--gameid", "terraverse"]), {
            env: display.env({ ...env, TERRAVERSE_HOME: join(home, "home") }),
            stdout: "pipe", stderr: "pipe", timeout: (opts.settle + 180 + (env.FRAMES ? Number(env.FRAMES) * Number(env.EVERY ?? 2) / 20 : 0)) * 1000, // (moving: its frames at 20 a second at worst)
        })
        writeFileSync(join(out, `log-${t}.txt`), run.stdout.toString() + run.stderr.toString())
        const taken = readdirSync(shots).filter(f => f.endsWith(".png")).sort()
        if (taken.length !== VIEWS)
            throw new Error(`at ${t} the game took ${taken.length} of ${VIEWS} pictures (exit ${run.exitCode}); its log: ${join(out, `log-${t}.txt`)}`)
        taken.forEach((f, i) => cpSync(join(shots, f), join(out, `${t}-${i}.png`)))
        // what drawing it cost: the perf report the game wrote once the last view was taken, its summary kept
        const reports = existsSync(join(home, `report-${t}`)) ? readdirSync(join(home, `report-${t}`)) : []
        if (reports.length !== 1)
            throw new Error(`at ${t} the game wrote ${reports.length} perf reports, not 1; its log: ${join(out, `log-${t}.txt`)}`)
        cpSync(join(home, `report-${t}`, reports[0], "summary.md"), join(out, `perf-${t}.md`))
        cpSync(join(home, `report-${t}`, reports[0], "frames.jsonl"), join(out, `frames-${t}.jsonl`))
    }
    if (!env.FRAMES)
        sheet(out, join(out, "sheet.png"))
    const was = join(look, opts.base)
    if (!env.FRAMES && opts.base !== opts.label && existsSync(join(was, "sheet.png"))) {
        await Bun.$`magick ${join(was, "sheet.png")} ${join(out, "sheet.png")} +append ${join(look, `${opts.base}-${opts.label}.png`)}`
        console.log(`\n${opts.base} | ${opts.label}: ${join(look, `${opts.base}-${opts.label}.png`)}`)
    }
    // what drawing the held views cost, GPU µs a frame: medians, as a few frames still loading would swamp a mean
    for (const t of opts.times) {
        const frames = readFileSync(join(out, `frames-${t}.jsonl`), "utf8").split("\n").filter(l => l).map(l => JSON.parse(l))
        const median = (name: string) => {
            const v = frames.map(f => f.counters?.[name]).filter((x): x is number => typeof x === "number").sort((a, b) => a - b)
            return v.length ? Math.round(v[Math.floor(v.length / 2)]) : "?"
        }
        const ms = frames.map(f => f.ms).sort((a, b) => a - b)
        console.log(`${t}: ${frames.length} frames, median ${ms[Math.floor(ms.length / 2)]} ms · GPU µs (median): frame ${median("GPU: frame")}, ` +
            `ground ${median("GPU: Map: ground marched")} (${median("Draws: Map: ground marched")} boxes), ` +
            `far ${median("GPU: Far view")}, shadows ${median("GPU: RenderShadowMapStep")}`)
    }
    console.log(`pictures: ${out}`)
} finally {
    display.stop()
    rmSync(home, { recursive: true, force: true })
    rmSync(engine, { force: true })
}

// Every view (a column each) by time (a row each), at half size
function sheet(dir: string, to: string) {
    const rows = opts.times.map(t => {
        const row = join(dir, `row-${t}.png`)
        const views = Array.from({ length: VIEWS }, (_, i) => join(dir, `${t}-${i}.png`))
        Bun.spawnSync(["magick", ...views, "-resize", "50%", "+append", row])
        return row
    })
    Bun.spawnSync(["magick", ...rows, "-append", to])
    for (const r of rows) rmSync(r)
}

function time(given: string) {
    const t = Number(given)
    if (!Number.isInteger(t) || t < 0 || t >= 24000) throw new Error(`TIMES are the engine's times of day, 0 to 23999, not "${given}"`)
    return t
}

function screen(given: string) {
    const m = given.match(/^(\d+)x(\d+)$/)
    if (!m) throw new Error(`SCREEN is width x height (SCREEN=1280x720), not "${given}"`)
    return { w: Number(m[1]), h: Number(m[2]) }
}
