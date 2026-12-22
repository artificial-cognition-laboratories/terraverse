<script setup lang="ts">
/**
 * The Live tab: what the frames cost as they stream, smooth because it's drawn
 * from the frames alone (no zones fetched). Frame time on top, then a chart
 * per kind of thread (each kind summed) with its costliest zones as lines, then
 * the counters by group. A row of groups under the frame chart shows a
 * group's charts at a time (tabs.ts), ordered as they came or by a measure
 * of the window, and Spikes: the frames that missed, and why. Always the newest frames: the wheel only sets how
 * many seconds that is. Click a moment to capture it for the Flame tab.
 *
 * Charts and their lines hold still. A chart, once shown, stays, in a fixed
 * order; a line, once chosen, stays, and new ones only fill a chart's free
 * places. A line with nothing for a while is a gap, not a reason to move.
 */
import { wheelDelta } from "./wheel.ts"
import { smoothEnd } from "./smoothEnd.ts"
import { computed, ref, watch } from "vue"
import type { PerfFrame } from "../../bridge/index.ts"
import { threadOrder } from "./capture.ts"
import { colorOf, IDLE } from "./colors.ts"
import { GROUPS, groupOf, TIME_UNITS } from "./counters.ts"
import FrameChart from "./FrameChart.vue"
import { SYSTEMS, systemTime } from "./systems.ts"
import LineChart, { type Series } from "./LineChart.vue"
import type { Window } from "./view.ts"
import SpikeList from "./SpikeList.vue"
import { RANKED, SORTS, statsOf, tabOf, tabsShown, type SortId, type Stats, type TabId } from "./tabs.ts"

const props = defineProps<{ frames: readonly PerfFrame[]; units: Record<string, string>; target: number | null; pinned: readonly string[] }>()
const emit = defineEmits<{ capture: [at: number]; span: [ms: number] }>()

const ZONE_LINES = 5
const COUNTER_LINES = 6
const SPAN = { least: 500, most: 15_000 }

// The window: ending at the engine's now, a little behind the newest frame;
// Shift-wheel sets its width.
const span = ref(SPAN.most) // opens on fifteen seconds; Shift-wheel zooms in
emit("span", span.value)
const end = smoothEnd(() => props.frames[props.frames.length - 1]?.end)
const win = computed<Window>(() => ({ startMs: end.value - span.value, endMs: end.value }))

/**
 * Charts kept: key → their lines' names, in the order first given. Only ever
 * added to, by the frames as they come (over the last two seconds, so a new
 * chart or line finds its place within a moment of starting to matter).
 */
type Kept = { title: string; order: number; names: string[]; kind: "zones" | "counters"; threads: Set<string> }
const kept = ref(new Map<string, Kept>())
const kindOf = (thread: string) => thread.replace(/[-\s]?\d+$/, "") // "Emerge-3" with "Emerge-0"
const counterOrder = (id: string) => 100 + Math.max(0, GROUPS.findIndex((g) => g.id === id)) + (id === "other" ? 50 : 0)

// Whether this message changed what's kept: only then do the charts below
// remake (remade every message, every chart redrew every frame's worth).
let changed = false
function chart(key: string, make: () => Kept) {
    let k = kept.value.get(key)
    if (!k) {
        kept.value.set(key, (k = make()))
        changed = true
    }
    return k
}
function fill(k: Kept, ranked: [string, number][], room: number) {
    for (const [name] of ranked.sort((a, b) => b[1] - a[1])) {
        if (k.names.length >= room) return
        if (!k.names.includes(name)) {
            k.names.push(name)
            changed = true
        }
    }
}
function addThread(k: Kept, thread: string) {
    if (k.threads.has(thread)) return
    k.threads.add(thread)
    changed = true
}

// Twice a second, not every message: each pass looks over two seconds of
// frames, and every message's was much of the page's garbage.
const RANK_EVERY_MS = 500
let ranked = -Infinity
watch(() => props.frames, (frames) => {
    const last = frames[frames.length - 1]
    if (!last || last.end - ranked < RANK_EVERY_MS) return
    ranked = last.end
    const zoneSums = new Map<string, Map<string, number>>()
    const counterPeaks = new Map<string, Map<string, number>>()
    for (let i = frames.length - 1; i >= 0 && frames[i]!.end > last.end - 2000; i--) {
        const f = frames[i]!
        for (const [thread, parts] of Object.entries(f.threads)) {
            const kind = kindOf(thread)
            addThread(chart(`zones:${kind}`, () => ({ title: kind, order: 0, names: [], kind: "zones", threads: new Set() })), thread)
            let sums = zoneSums.get(kind)
            if (!sums) zoneSums.set(kind, (sums = new Map()))
            for (const [name, ms] of Object.entries(parts)) if (!IDLE.has(name)) sums.set(name, (sums.get(name) ?? 0) + ms)
        }
        for (const [name, v] of Object.entries(f.counters)) {
            if (TIME_UNITS.has(props.units[name] ?? "")) continue // a zone already, charted above
            const group = groupOf(name).id
            let peaks = counterPeaks.get(group)
            if (!peaks) counterPeaks.set(group, (peaks = new Map()))
            peaks.set(name, Math.max(peaks.get(name) ?? 0, v))
        }
    }
    for (const [kind, sums] of zoneSums) {
        const k = kept.value.get(`zones:${kind}`)
        if (k) fill(k, [...sums.entries()], ZONE_LINES)
    }
    for (const [group, peaks] of counterPeaks) {
        const title = group === "other" ? "Other" : (GROUPS.find((g) => g.id === group)?.title ?? group)
        fill(chart(`counters:${group}`, () => ({ title: title, order: counterOrder(group), names: [], kind: "counters", threads: new Set() })),
            [...peaks.entries()], COUNTER_LINES)
    }
    if (changed) kept.value = new Map(kept.value) // the charts below follow
    changed = false
}, { immediate: true })

const zoneValue = (k: Kept, name: string) => (f: PerfFrame) => {
    let sum = 0
    for (const t of k.threads) sum += f.threads[t]?.[name] ?? 0
    return sum
}
const counterValue = (name: string) => (f: PerfFrame) => f.counters[name] ?? Number.NaN
const charts = computed(() => [...kept.value.entries()]
    .filter(([, k]) => k.names.length)
    .sort(([a, ka], [b, kb]) => ka.order - kb.order || (ka.kind === "zones" ? threadOrder(ka.title, kb.title) : a.localeCompare(b)))
    .map(([key, k]) => ({
        key: key,
        title: k.kind === "zones" && k.threads.size > 1 ? `${k.title} ×${k.threads.size}` : k.title,
        counters: k.kind === "counters",
        series: k.names.map((name): Series => k.kind === "zones"
            ? { name: name, color: colorOf(name), value: zoneValue(k, name) }
            : { name: name, color: colorOf(name), value: counterValue(name), unit: props.units[name] ?? "" }),
    })))
const pinnedSeries = computed<Series[]>(() => props.pinned.map((name) => ({ name: name, color: colorOf(name), value: counterValue(name), unit: props.units[name] ?? "" })))
/**
 * A chart a system (systems.ts), once it's shown up: one that never runs here
 * isn't drawn. Only the newest frames are looked at, and once shown it stays.
 */
const shownSystems = ref(new Set<string>())
watch(() => props.frames, (frames) => {
    let added = false
    for (let i = Math.max(0, frames.length - 30); i < frames.length; i++)
        for (const sys of SYSTEMS)
            if (!shownSystems.value.has(sys.title) && systemTime(sys, frames[i]!) > 0) {
                shownSystems.value.add(sys.title)
                added = true
            }
    if (added) shownSystems.value = new Set(shownSystems.value)
}, { immediate: true })
const systemCharts = computed(() => SYSTEMS
    .filter((sys) => shownSystems.value.has(sys.title))
    .map((sys) => ({ key: `system:${sys.title}`, title: sys.title, bounds: true, height: 72, counters: false,
        series: [{ name: "time", color: colorOf(sys.title), value: (f: PerfFrame) => systemTime(sys, f) }] as Series[] })))

// every chart in the order it came: the systems, then each thread kind's and counter group's
const allCharts = computed(() => [
    ...systemCharts.value,
    ...charts.value.map((c) => ({ ...c, bounds: false, height: 70 })),
])
const tab = ref<TabId>("all")
const sort = ref<SortId>("order")
const tabs = computed(() => tabsShown(allCharts.value.map((c) => c.title)))

// each chart's measure over the window, twice a second (each is a sort of every frame's value)
const stats = ref(new Map<string, Stats>())
let measured = -Infinity
watch([() => props.frames, sort], ([frames]) => {
    const last = frames[frames.length - 1]
    if (sort.value === "order" || !last || last.end - measured < RANK_EVERY_MS) return
    measured = last.end
    const inside = frames.filter((f) => f.end > win.value.startMs)
    stats.value = new Map(allCharts.value.map((c) => [c.key, statsOf(inside, (f) => c.series.reduce((sum, s) => sum + (s.value(f) || 0), 0))]))
}, { immediate: true })
const shown = computed(() => {
    const list = allCharts.value.filter((c) => tab.value === "all" || tabOf(c.title) === tab.value)
    if (sort.value === "order") return list
    const rank = RANKED[sort.value]
    // counters aren't time: they keep their order, after the timed charts
    const by = (c: (typeof list)[number]) => (c.counters ? -1 : rank(stats.value.get(c.key) ?? { mean: 0, median: 0, p99: 0, max: 0 }))
    return [...list].sort((a, b) => Number(a.counters) - Number(b.counters) || by(b) - by(a))
})
const windowFrames = computed(() => props.frames.filter((f) => f.end > win.value.startMs))

const box = ref<HTMLElement | null>(null)
const cursor = ref<number | null>(null)
const msAt = (event: MouseEvent) => {
    const rect = box.value?.getBoundingClientRect()
    if (!rect) return null
    return win.value.startMs + ((event.clientX - rect.left) / rect.width) * (win.value.endMs - win.value.startMs)
}
function onClick(event: MouseEvent) {
    const at = msAt(event)
    if (at !== null) emit("capture", at)
}
// Shift-wheel sets the span; the wheel alone scrolls the charts.
function onWheel(event: WheelEvent) {
    if (!event.shiftKey) return
    event.preventDefault()
    span.value = Math.min(SPAN.most, Math.max(SPAN.least, span.value * Math.exp(wheelDelta(event) * 0.0015)))
    emit("span", span.value)
}
</script>

<template>
    <div v-if="frames.length" ref="box" class="live" @mousemove="(e: MouseEvent) => (cursor = msAt(e))" @mouseleave="cursor = null"
        @wheel="onWheel">
        <FrameChart v-if="target !== null" :frames="frames" :target="target" :window="win" :cursor="cursor" :height="140" @click="onClick" />
        <div class="groups" @click.stop>
            <button v-for="t in tabs" :key="t.id" :class="{ on: tab === t.id }" @click="tab = t.id">{{ t.label }}</button>
            <span class="gap" />
            <select v-if="tab !== 'spikes'" v-model="sort" aria-label="Order the charts by">
                <option v-for="s in SORTS" :key="s.id" :value="s.id">{{ s.label }}</option>
            </select>
        </div>
        <SpikeList v-if="tab === 'spikes'" :frames="windowFrames" :now="win.endMs" @capture="(at: number) => emit('capture', at)" />
        <div v-else @click="onClick">
            <LineChart v-if="pinnedSeries.length" title="Pinned" :frames="frames" :window="win" :series="pinnedSeries" :height="80"
                :cursor="cursor" />
            <LineChart v-for="c in shown" :key="c.key" :title="c.title" :frames="frames" :window="win" :series="c.series" :height="c.height"
                :cursor="cursor" :bounds="c.bounds" />
        </div>
    </div>
    <p v-else class="waiting">Waiting for frames from the engine…</p>
</template>

<style scoped>
.live { height: 100%; min-height: 0; overflow-y: auto; cursor: crosshair; }
.groups { position: sticky; top: 0; z-index: 1; display: flex; align-items: stretch; height: 26px; border-bottom: 1px solid var(--dt-line);
    background: var(--dt-rail); cursor: default; }
.groups button { position: relative; padding: 0 9px; border: 0; background: none; color: var(--dt-dim); font: inherit; font-size: 11px; white-space: nowrap; }
.groups button:hover { color: var(--dt-ink); background: var(--dt-hover); }
.groups button.on { color: var(--dt-ink); }
.groups button.on::after { content: ""; position: absolute; left: 6px; right: 6px; bottom: 0; height: 2px; background: var(--dt-accent); }
.gap { flex: 1; }
select { margin: 3px 6px; border: 1px solid var(--dt-line); border-radius: 2px; background: var(--dt-menu); color: var(--dt-ink); font: inherit; font-size: 11px; }
.waiting { height: 100%; display: grid; place-items: center; margin: 0; color: var(--dt-faint); }
</style>
