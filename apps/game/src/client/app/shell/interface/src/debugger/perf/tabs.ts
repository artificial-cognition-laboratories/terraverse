import type { PerfFrame } from "../../bridge/index.ts"

/**
 * The Live tab's row of groups: which charts each shows, by their titles. A
 * table of title prefixes, first match wins (Far before Render, so the far
 * view's render steps are the Far tab's); a chart no row claims is Other's.
 * A chart is a system's ("Water: look"), a thread kind's ("Far tiles") or a
 * counter group's ("Plants"), all matched alike.
 */
export const TABS = [
    { id: "far", label: "Far", prefixes: ["Far ", "Render: far", "GPU: far"] },
    { id: "plants", label: "Plants", prefixes: ["Plant", "Render: plants", "GPU: plants"] },
    { id: "water", label: "Water", prefixes: ["Water", "Render: water", "GPU: water"] },
    { id: "map", label: "Map", prefixes: ["Map", "Draw list", "Meshing", "MeshUpdate", "Render: map", "GPU: map"] },
    { id: "physics", label: "Physics", prefixes: ["Physics", "Ground", "Body"] },
    { id: "render", label: "Render", prefixes: ["Render", "GPU", "Draw calls", "Triangles", "Present", "Main"] },
    { id: "budget", label: "Budget", prefixes: ["Frame budget"] },
    { id: "ui", label: "UI", prefixes: ["UI"] },
    { id: "server", label: "Server", prefixes: ["Server", "Emerge"] },
] as const

export type TabId = "all" | "spikes" | (typeof TABS)[number]["id"] | "other"

export function tabOf(title: string): TabId {
    return TABS.find((t) => t.prefixes.some((p) => title.startsWith(p)))?.id ?? "other"
}

/** The row as shown: All first, Spikes last, and only groups with a chart in them. */
export function tabsShown(titles: readonly string[]): { id: TabId; label: string }[] {
    const present = new Set(titles.map(tabOf))
    return [
        { id: "all", label: "All" },
        ...TABS.filter((t) => present.has(t.id)),
        ...(present.has("other") ? [{ id: "other" as const, label: "Other" }] : []),
        { id: "spikes", label: "Spikes" },
    ]
}

/** How the charts are ordered: as they came, or by a measure of the window. */
export const SORTS = [
    { id: "order", label: "Order" },
    { id: "mean", label: "Most time" },
    { id: "spike", label: "Worst spikes" },
    { id: "volatile", label: "Most volatile" },
] as const
export type SortId = (typeof SORTS)[number]["id"]

/** A chart's value through the window: each frame's lines summed. */
export type Stats = { mean: number; median: number; p99: number; max: number }

export function statsOf(frames: readonly PerfFrame[], value: (f: PerfFrame) => number): Stats {
    const values: number[] = []
    for (const f of frames) {
        const v = value(f)
        if (Number.isFinite(v)) values.push(v)
    }
    if (!values.length) return { mean: 0, median: 0, p99: 0, max: 0 }
    values.sort((a, b) => a - b)
    const at = (q: number) => values[Math.min(values.length - 1, Math.floor(q * values.length))]!
    return { mean: values.reduce((a, b) => a + b, 0) / values.length, median: at(0.5), p99: at(0.99), max: values[values.length - 1]! }
}

/**
 * The measure a sort ranks by, biggest first. Volatile is how far the worst
 * frames stand above a usual one: a zone cheap most frames that sometimes
 * blows up (a stutter) ranks over one steadily dear. Its usual is floored at
 * 0.05 ms, or a zone idle most frames is infinitely volatile.
 */
export const RANKED: Record<Exclude<SortId, "order">, (s: Stats) => number> = {
    mean: (s) => s.mean,
    spike: (s) => s.p99,
    volatile: (s) => (s.p99 < 0.2 ? 0 : s.p99 / Math.max(s.median, 0.05)),
}
