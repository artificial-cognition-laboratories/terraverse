<script setup lang="ts">
import { computed } from "vue"
import type { LabProfile } from "../bridge/index.ts"

/**
 * A line's cross-section (lab/inspect.ts): the land's height along it, the water over it, and each part's share as
 * its own line under it (what that part adds at each step, + or −), in one colour each. Drawn to fit: heights on the
 * left, blocks along under it.
 */
const props = defineProps<{ profile: LabProfile }>()
const W = 600, H = 220, PAD = 28
const COLOURS = ["#6fb3ff", "#f0c05a", "#8fd18f", "#e39a7a", "#c792ea", "#7fdbca", "#ff8fa3", "#bbbbbb"]

const shape = computed(() => {
    const p = props.profile
    const n = p.heights.length
    const parts = Object.entries(p.parts).filter(([, v]) => v.some((x) => Math.abs(x) >= 0.05))
    const all = [...p.heights, ...parts.flatMap(([, v]) => v), 0]
    const lo = Math.min(...all), hi = Math.max(...all, lo + 1)
    const x = (i: number) => PAD + (i / Math.max(1, n - 1)) * (W - PAD - 6)
    const y = (v: number) => 6 + (1 - (v - lo) / (hi - lo)) * (H - PAD - 6)
    const path = (vs: number[]) => vs.map((v, i) => `${i ? "L" : "M"}${x(i).toFixed(1)},${y(v).toFixed(1)}`).join("")
    const ground = `${path(p.heights)}L${x(n - 1)},${H - PAD}L${x(0)},${H - PAD}Z`
    const water = p.water.map((w, i) => {
        const h = p.heights[i] ?? 0
        return w !== null && w > h ? `M${x(i).toFixed(1)},${y(w).toFixed(1)}L${x(i).toFixed(1)},${y(h).toFixed(1)}` : ""
    }).join("")
    return {
        ground: ground, top: path(p.heights), water: water, zero: y(0), lo: lo, hi: hi,
        parts: parts.map(([name, v], k) => ({ name: name, d: path(v), colour: COLOURS[k % COLOURS.length] })),
    }
})
</script>

<template>
    <div class="profile">
        <svg :viewBox="`0 0 ${W} ${H}`" preserveAspectRatio="none">
            <line :x1="PAD" :x2="W" :y1="shape.zero" :y2="shape.zero" class="sea" />
            <path :d="shape.ground" class="ground" />
            <path :d="shape.water" class="water" />
            <path :d="shape.top" class="top" />
            <path v-for="p in shape.parts" :key="p.name" :d="p.d" :stroke="p.colour" class="part" />
            <text :x="2" y="12" class="axis">{{ Math.round(shape.hi) }}</text>
            <text :x="2" :y="H - PAD" class="axis">{{ Math.round(shape.lo) }}</text>
            <text :x="W - 4" :y="H - 8" class="axis end">{{ Math.round(profile.length) }} blocks</text>
        </svg>
        <div class="legend">
            <span v-for="p in shape.parts" :key="p.name"><i :style="{ background: p.colour }" />{{ p.name }}</span>
        </div>
    </div>
</template>

<style scoped>
.profile { display: flex; flex-direction: column; gap: 6px; min-width: 0; }
svg { width: 100%; height: 220px; }
.ground { fill: rgb(120 110 80 / 0.35); }
.top { fill: none; stroke: var(--ink); stroke-width: 1.5; vector-effect: non-scaling-stroke; }
.water { stroke: #3a78c8; stroke-width: 2; vector-effect: non-scaling-stroke; }
.part { fill: none; stroke-width: 1; vector-effect: non-scaling-stroke; opacity: 0.9; }
.sea { stroke: #3a78c8; stroke-dasharray: 3 3; vector-effect: non-scaling-stroke; }
.axis { fill: var(--ink-faint); font: 10px var(--font-mono); }
.end { text-anchor: end; }
.legend { display: flex; flex-wrap: wrap; gap: 4px 10px; font: 0.68rem var(--font-mono); color: var(--ink-dim); }
.legend i { display: inline-block; width: 8px; height: 8px; margin-right: 4px; }
</style>
