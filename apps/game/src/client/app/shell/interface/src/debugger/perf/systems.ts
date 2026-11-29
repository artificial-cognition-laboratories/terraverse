import type { PerfFrame } from "../../bridge/index.ts"

/**
 * The Live tab's per-system charts, as the engine's graphs were: one each, its
 * time in µs on a scale of its own. A table, so a system is one row.
 *
 * `thread`: the kind of thread it runs on ("Main", "Server", a pool's name;
 * "*" any). `zones`: its zone's name, or names it's gone by, the first a
 * thread has counted (never summed: one may be inside another). Or
 * `counter`: a part timed by hand and reported in µs (the water's stages).
 */
export const SYSTEMS = [
    { title: "Physics (player)", thread: "Main", zones: ["Body move"] },
    { title: "Ground read", thread: "Main", zones: ["Physics: ground read"] },
    { title: "Water", thread: "Main", zones: ["Water all"] },
    // the main thread's part (what reads the map), then the water's thread's (the grid's own work)
    { title: "Water: scan", thread: "Main", zones: ["Water: scan"] },
    { title: "Water: collect", thread: "Main", zones: ["Water: collect"] },
    { title: "Water: flat", thread: "Main", zones: ["Water: flat"] },
    { title: "Water: drops", thread: "Main", zones: ["Water: drops"] },
    { title: "Water thread", thread: "Water", zones: ["Water thread"] },
    { title: "Water thread: place", thread: "Water", zones: ["Water thread: place"] },
    { title: "Water thread: run", thread: "Water", zones: ["Water thread: run"] },
    { title: "Water thread: texels", thread: "Water", zones: ["Water thread: texels"] },
    { title: "Far view", thread: "Main", zones: ["Far view update"] },
    { title: "Far view: install", thread: "Main", zones: ["Far view: install"] },
    { title: "Far view: upload", thread: "Main", zones: ["Far view: upload"] },
    { title: "Far view: repaint", thread: "Main", zones: ["Far view: repaint"] },
    { title: "Far view: choose", thread: "Main", zones: ["Far view: choose"] },
    { title: "Far view: want", thread: "Main", zones: ["Far view: want"] },
    { title: "Far view: quarter", thread: "Main", zones: ["Far view: quarter"] },
    { title: "Far view: evict", thread: "Main", zones: ["Far view: evict"] },
    { title: "Plants", thread: "Main", zones: ["Plants update"] },
    { title: "Plants: scan", thread: "Main", zones: ["Plants scan"] },
    { title: "Plants: bend", thread: "Main", zones: ["Plants bend"] },
    { title: "Render: plants", thread: "Main", zones: ["Plants render"] },
    { title: "Plants: placed (thread)", thread: "Plants placed", zones: ["Plants placed"] },
    { title: "Plants: bend springs (thread)", thread: "Plants bend", zones: ["Plants bend: springs"] },
    { title: "Plants: placed taken", thread: "Main", zones: ["Plants placed: taken"] },
    { title: "Plants: meshes made", thread: "Plant meshes", zones: ["Plant mesh"] },
    { title: "Plants: meshes grown", thread: "Plant meshes", zones: ["Plant mesh: grown"] },
    { title: "Plants: meshes voxels", thread: "Plant meshes", zones: ["Plant mesh: voxels"] },
    { title: "Draw list", thread: "Main", zones: ["CM::updateDrawList()"] },
    { title: "Draw list: block loop", counter: "Draw list: loop" },
    { title: "Draw list: placing blocks", counter: "Draw list: transform" },
    { title: "Water: flat slowest block", counter: "Water: flat slowest block" },
    { title: "Water: flat blocks waiting", counter: "Water: flat blocks waiting" },
    { title: "Water: frames behind", counter: "Water: frames behind" },
    { title: "Client: upload mesh", thread: "Main", zones: ["Client: upload mesh"] },
    { title: "Frame budget: free old meshes", counter: "Frame budget: free old meshes" },
    { title: "Frame budget: pool", counter: "Frame budget: pool" },
    { title: "Frame budget: spent", counter: "Frame budget: spent" },
    { title: "Frame budget: adopt meshes", counter: "Frame budget: adopt meshes" },
    { title: "Frame budget: choose plants", counter: "Frame budget: choose plants" },
    { title: "Frame budget: far tiles installed", counter: "Frame budget: far tiles installed" },
    { title: "Render", thread: "Main", zones: ["Draw3D"] },
    { title: "Render: map", thread: "Main", zones: ["renderMap"] },
    { title: "Render: far view", thread: "Main", zones: ["Far view render"] },
    { title: "Render: space", thread: "Main", zones: ["Space render"] },
    { title: "Render: water", thread: "Main", zones: ["Water render"] },
    { title: "Render: far view mask", thread: "Main", zones: ["Far view: mask"] },
    { title: "Render: far view place", thread: "Main", zones: ["Far view: place"] },
    { title: "Render: far view under", thread: "Main", zones: ["Far view: under"] },
    { title: "Render: far view land", thread: "Main", zones: ["Far view: land"] },
    // the GPU's own time (render/gputime: read a few frames late)
    { title: "GPU: frame", counter: "GPU: frame" },
    { title: "GPU: world (Draw3D)", counter: "GPU: Draw3D" },
    { title: "GPU: map solid", counter: "GPU: Map: solid" },
    { title: "GPU: map transparent", counter: "GPU: Map: transparent" },
    { title: "GPU: far view", counter: "GPU: Far view" },
    { title: "GPU: far view under", counter: "GPU: Far view: under" },
    { title: "GPU: far view land", counter: "GPU: Far view: land" },
    { title: "GPU: plants", counter: "GPU: Plants" },
    { title: "GPU: space", counter: "GPU: Space" },
    { title: "GPU: water", counter: "GPU: Water" },
    { title: "GPU: post-processing", counter: "GPU: PostProcessingStep" },
    { title: "GPU: HUD", counter: "GPU: DrawHUD" },
    { title: "GPU: UI page", counter: "GPU: UI page" },
    { title: "GPU: debugger", counter: "GPU: Debugger" },
    { title: "UI", thread: "Main", zones: ["UI"] },
    { title: "UI: inbox", thread: "Main", zones: ["UI: inbox"] },
    { title: "UI: state", thread: "Main", zones: ["UI: state"] },
    { title: "UI: page paint", thread: "*", zones: ["Page paint"] },
    { title: "UI: page upload", thread: "Main", zones: ["Page upload"] },
    { title: "UI: page frame gap", counter: "UI: page frame gap" },
    { title: "UI: page longest task", counter: "UI: page longest task" },
    { title: "UI: input to paint", counter: "UI: input to paint" },
    { title: "UI: input to screen", counter: "UI: input to screen" },
    { title: "Present", thread: "Main", zones: ["Present"] },
    { title: "Server step", thread: "Server", zones: ["Server::AsyncRunStep()", "AsyncRunStep"] },
    { title: "Server: environment", thread: "Server", zones: ["Server: environment"] },
    { title: "Server: sending blocks", thread: "Server", zones: ["Server::SendBlocks(): Collect list"] },
    { title: "Server: matter", thread: "Server", zones: ["Server: matter"] },
    { title: "Server: mods", thread: "Server", zones: ["Server: mods (sidecar)"] },
    { title: "Server: weather", thread: "Server", zones: ["Server: weather"] },
    { title: "Server: players", thread: "Server", zones: ["Server: players"] },
    // a chunk's generation, by step (every Emerge thread together)
    { title: "Server: generate chunk", thread: "Emerge", zones: ["EmergeThread: Mapgen::makeChunk"] },
    { title: "Server: generate terrain", thread: "Emerge", zones: ["Terra: terrain"] },
    { title: "Server: generate rises", thread: "Emerge", zones: ["Terra: rises"] },
    { title: "Server: generate surface", thread: "Emerge", zones: ["Terra: surface"] },
    { title: "Server: generate ores", thread: "Emerge", zones: ["Terra: ores and decorations"] },
    { title: "Server: generate planting", thread: "Emerge", zones: ["Terra: planting"] },
    { title: "Server: generate dust", thread: "Emerge", zones: ["Terra: dust"] },
    { title: "Server: generate liquid", thread: "Emerge", zones: ["Terra: liquid"] },
    { title: "Server: generate light", thread: "Emerge", zones: ["Terra: light"] },
    { title: "Ground shapes", thread: "Physics ground", zones: ["Physics: ground shape"] },
    { title: "Meshing", thread: "MeshUpdate", zones: ["MapBlockMesh"] },
    // each kind of node's share of it (every mesh thread together, timed node by node)
    { title: "Meshing: cut ground", counter: "Mesh time: cut ground" },
    { title: "Meshing: solid", counter: "Mesh time: solid" },
    { title: "Meshing: liquid", counter: "Mesh time: liquid" },
    { title: "Meshing: leaves", counter: "Mesh time: leaves" },
    { title: "Meshing: plantlike", counter: "Mesh time: plantlike" },
    { title: "Meshing: nodebox", counter: "Mesh time: nodebox" },
    { title: "Meshing: mesh", counter: "Mesh time: mesh" },
    { title: "Meshing: other", counter: "Mesh time: other" },
    { title: "Far tiles", thread: "*", zones: ["Far tile", "Far view: tile built"] },
    // the far tile workers' stages (every worker together: more than a frame's time when they're all busy)
    { title: "Far tiles: cache read", thread: "Far tiles", zones: ["Far tile: cache read"] },
    { title: "Far tiles: build", thread: "Far tiles", zones: ["Far tile: build"] },
    { title: "Far tiles: columns", thread: "Far tiles", zones: ["Far tile: columns"] },
    { title: "Far tiles: stands", thread: "Far tiles", zones: ["Far tile: stands"] },
    { title: "Far tiles: shapes grown", thread: "Far tiles", zones: ["Far tile: shape grown"] },
    { title: "Far tiles: mesh", thread: "Far tiles", zones: ["Far tile: mesh"] },
    { title: "Far tiles: build L0", thread: "Far tiles", zones: ["Far tile: build L0"] },
    { title: "Far tiles: build L1", thread: "Far tiles", zones: ["Far tile: build L1"] },
    { title: "Far tiles: build L2", thread: "Far tiles", zones: ["Far tile: build L2"] },
    { title: "Far tiles: build L3", thread: "Far tiles", zones: ["Far tile: build L3"] },
    { title: "Far tiles: build L4", thread: "Far tiles", zones: ["Far tile: build L4"] },
    { title: "Far tiles: build L5", thread: "Far tiles", zones: ["Far tile: build L5"] },
    { title: "Far tiles: build L6+", thread: "Far tiles", zones: ["Far tile: build L6", "Far tile: build L7", "Far tile: build L8"] },
] as const satisfies readonly ({ title: string; thread: string; zones: readonly string[] } | { title: string; counter: string })[]

export type System = (typeof SYSTEMS)[number]

/** "Emerge-3" and "MeshUpdate 2" are their kind's. */
export const threadKind = (thread: string) => thread.replace(/[-\s]?\d+$/, "")

/**
 * A system's time in a frame (ms), every thread of its kind together. Every
 * system's found at once the first a frame's asked, and kept with it: a chart
 * asks of thousands of frames each draw, and finding it each time (the
 * threads' entries, their kinds by a regex) was garbage enough that the
 * page's collector stalled its frames, the charts juddering.
 */
export function systemTime(system: System, f: PerfFrame): number {
    let times = known.get(f)
    if (!times) known.set(f, (times = measure(f)))
    return times[INDEX.get(system)!]!
}

const INDEX = new Map<System, number>(SYSTEMS.map((s, i) => [s, i]))
const known = new WeakMap<PerfFrame, Float64Array>()
const kinds = new Map<string, string>() // a thread's name to its kind, once each

function measure(f: PerfFrame): Float64Array {
    const out = new Float64Array(SYSTEMS.length)
    for (let i = 0; i < SYSTEMS.length; i++) {
        const system = SYSTEMS[i]!
        if ("counter" in system) out[i] = (f.counters[system.counter] ?? 0) / 1000 // µs
    }
    for (const thread in f.threads) {
        let kind = kinds.get(thread)
        if (kind === undefined) kinds.set(thread, (kind = threadKind(thread)))
        const parts = f.threads[thread]!
        for (let i = 0; i < SYSTEMS.length; i++) {
            const system = SYSTEMS[i]!
            if ("counter" in system || (system.thread !== "*" && kind !== system.thread)) continue
            for (const zone of system.zones) {
                const v = parts[zone]
                if (v !== undefined) {
                    out[i] = out[i]! + v
                    break
                }
            }
        }
    }
    return out
}
