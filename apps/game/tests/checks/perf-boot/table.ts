// A boot run as text: each start-up step, nested where one ran inside another (the server's
// init inside the game's start, each mod inside the mods), then the milestones since the
// process started; beside each, the last run like it.

export type Run = {
    when: string
    rev: string
    dirty: boolean
    label: string
    run: string
    screen: string
    pinned: number | null
    display?: "gpu" | "soft" // (absent: before it was chosen, Xvfb)
    wall: number
    load: number // the machine's, as it began: a busy one is slower
    settled: boolean
    marks: { what: string, start: number, ms: number }[]
    mods: { what: string, ms: number }[]
    milestones: Record<string, number | null>
    blocks: number
    left: { decode: number, mesh: number }
    tiles: number
}

export function Table(opts: { run: Run, last: Run | undefined }) {
    const run = opts.run
    const last = opts.last
    const rows: string[] = []
    const WIDTH = 46

    // a step's depth: how many others it ran inside, begun within one and ended by its end
    // (steps one after another share the instant between them, and the times are rounded:
    // a step at another's very end isn't in it, nor one hardly shorter)
    const inside = (m: Run["marks"][number]) => run.marks.filter(o => o !== m && o.ms > m.ms + 1
        && o.start <= m.start && m.start < o.start + o.ms - 0.2 && m.start + m.ms <= o.start + o.ms + 0.2).length
    const lastMark = (what: string) => last?.marks.find(m => m.what === what)?.ms
    const lastMod = (what: string) => last?.mods.find(m => m.what === what)?.ms

    rows.push(`${"start-up step".padEnd(WIDTH)} ${"ms".padStart(8)} ${last ? "    was" : ""}`)
    let before = 0
    for (const m of [...run.marks].sort((a, b) => a.start - b.start || b.ms - a.ms)) {
        // (a step that took no time sits where it fell, beside the one before it)
        const depth = m.ms < 0.05 ? before : inside(m)
        before = depth
        rows.push(row(`${"  ".repeat(depth)}${m.what}`, m.ms, lastMark(m.what)))
        // each mod's load, under the step that started them
        if (m.what === "Server: TypeScript mods")
            for (const mod of run.mods)
                rows.push(row(`${"  ".repeat(depth + 1)}${mod.what}`, mod.ms, lastMod(mod.what)))
    }
    rows.push("")
    rows.push(`${"since the process started".padEnd(WIDTH)} ${"ms".padStart(8)}`)
    for (const [what, at] of Object.entries(run.milestones))
        rows.push(row(what, at, last?.milestones[what] ?? undefined))
    rows.push("")
    if (run.left.decode > 0 || run.left.mesh > 0)
        rows.push(`left waiting at the end: ${run.left.decode} blocks to decode, ${run.left.mesh} mesh asks (the edge's wait on neighbours; a block stuck undecoded is a bug)`)
    rows.push(`${run.blocks} map blocks, ${run.tiles} far tiles; load ${run.load} as it began; wall ${(run.wall / 1000).toFixed(1)} s${run.settled ? "" : "; NOT SETTLED by the limit: the last two are missing"}${run.dirty ? "; uncommitted changes" : ""} (${run.rev})`)

    function row(what: string, ms: number | null, was: number | undefined) {
        const now = ms === null ? "-" : ms < 10 && ms > 0 ? ms.toFixed(1) : ms.toFixed(0)
        const then = was === undefined || was === null ? "" : `${was.toFixed(0).padStart(7)}${change(ms, was)}`
        return `${what.slice(0, WIDTH).padEnd(WIDTH)} ${now.padStart(8)} ${then}`
    }

    return { text: () => rows.join("\n") }
}

// How much a step moved, when it's enough to read: a tenth and 50 ms
function change(now: number | null, was: number) {
    if (now === null) return ""
    const d = now - was
    if (Math.abs(d) < 50 || Math.abs(d) < was * 0.1) return ""
    return `  ${d > 0 ? "+" : ""}${(d / 1000).toFixed(1)} s`
}
