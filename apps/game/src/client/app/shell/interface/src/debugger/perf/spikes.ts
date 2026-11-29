import type { PerfFrame } from "../../bridge/index.ts"
import { SYSTEMS, systemTime } from "./systems.ts"

/**
 * The frames that missed their time, each with what ran long in it: the
 * systems on the main thread (or timed by hand, or the GPU's) that took well
 * over their usual. The usual is each one's median over the frames looked
 * at, so a system steadily dear isn't blamed for every spike, only one that
 * jumped. A worker's systems never count: they don't hold a frame up.
 */
export const SPIKE = { work_ms: 20, over_ms: 0.75, culprits: 4 }

export type Culprit = { title: string; ms: number; over: number }
export type Spike = { at: number; ms: number; work: number; culprits: Culprit[] }

const BLAMED = SYSTEMS.filter((s) => "counter" in s || s.thread === "Main")

const workOf = (f: PerfFrame) => Math.max(0, f.end - f.start - (f.threads["Main"]?.["Wait"] ?? 0))

export function spikesOf(frames: readonly PerfFrame[]): Spike[] {
    const medians = BLAMED.map((sys) => {
        const v = frames.map((f) => systemTime(sys, f)).sort((a, b) => a - b)
        return v[Math.floor(v.length / 2)] ?? 0
    })
    const out: Spike[] = []
    for (const f of frames) {
        const work = workOf(f)
        if (work < SPIKE.work_ms) continue
        const culprits: Culprit[] = []
        BLAMED.forEach((sys, i) => {
            const ms = systemTime(sys, f)
            const over = ms - medians[i]!
            if (over >= SPIKE.over_ms) culprits.push({ title: sys.title, ms: ms, over: over })
        })
        // a system's parts are in it too ("Water" holds "Water: look"): the parts say more, so the whole's dropped
        // when one of its parts explains most of it
        const kept = culprits.filter((c) => !culprits.some((p) => p.title.startsWith(`${c.title}: `) && p.over >= c.over * 0.5))
        kept.sort((a, b) => b.over - a.over)
        out.push({ at: f.start, ms: f.end - f.start, work: work, culprits: kept.slice(0, SPIKE.culprits) })
    }
    return out.reverse() // newest first
}

/** What the spikes have in common: each culprit's count and its time over, the most blamed first. */
export function blamed(spikes: readonly Spike[]): { title: string; count: number; over: number }[] {
    const by = new Map<string, { title: string; count: number; over: number }>()
    for (const s of spikes)
        for (const c of s.culprits) {
            const b = by.get(c.title) ?? { title: c.title, count: 0, over: 0 }
            b.count++
            b.over += c.over
            by.set(c.title, b)
        }
    return [...by.values()].sort((a, b) => b.over - a.over)
}
