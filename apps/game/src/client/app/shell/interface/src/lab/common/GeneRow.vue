<script setup lang="ts">
import { computed, ref, watch } from "vue"
import type { LabGene } from "./types.ts"

/**
 * One gene on a lab's bench (floragen's, faunagen's): a slider over the gene's whole range with its preset's band marked under it, its value
 * (and what the site grew of it), and whether it's held through rolls and neighbours. Sent on release.
 */
const props = defineProps<{ gene: LabGene; moved: boolean }>()
const emit = defineEmits<{ set: [value: number]; hold: [held: boolean] }>()
const draft = ref<number | null>(null) // while dragging: the engine's answer replaces it
watch(() => props.gene.value, () => { draft.value = null })

const g = computed(() => props.gene)
const shown = computed(() => draft.value ?? g.value.value)
const at = (v: number) => ((v - g.value.lo) / (g.value.hi - g.value.lo)) * 100
const band = computed(() => g.value.kindLo === undefined || g.value.kindHi === undefined ? null
    : { left: `${at(g.value.kindLo)}%`, width: `${Math.max(1, at(g.value.kindHi) - at(g.value.kindLo))}%` })
const step = computed(() => g.value.whole ? 1 : (g.value.hi - g.value.lo) / 200)
const text = (v: number) => g.value.whole ? String(Math.round(v)) : Math.abs(v) >= 10 ? v.toFixed(1) : v.toFixed(2)
const grown = computed(() => text(g.value.grown) === text(shown.value) ? null : text(g.value.grown))
function input(event: Event) { draft.value = Number((event.target as HTMLInputElement).value) }
function change() { if (draft.value !== null) emit("set", draft.value) }
</script>

<template>
    <div class="gene" :class="{ held: gene.held, moved: moved }">
        <div class="row">
            <button type="button" class="hold" :aria-pressed="gene.held" :title="gene.held ? 'Held: rolls and neighbours leave it' : 'Hold it'"
                @click="emit('hold', !gene.held)">{{ gene.held ? "■" : "□" }}</button>
            <span class="label">{{ gene.label }}</span>
            <span class="value">{{ text(shown) }}<small v-if="grown"> → {{ grown }}</small></span>
        </div>
        <div class="track">
            <input type="range" :min="gene.lo" :max="gene.hi" :step="step" :value="shown" :style="{ '--fill': `${at(shown)}%` }"
                @input="input" @change="change">
            <span v-if="band" class="band" :style="band" title="Its preset's range" />
        </div>
    </div>
</template>

<style scoped>
.gene { display: flex; flex-direction: column; gap: 3px; min-width: 0; }
.row { display: flex; align-items: center; gap: 6px; min-width: 0; font-size: 0.74rem; }
.label { flex: 1; min-width: 0; overflow: hidden; color: var(--ink-dim); white-space: nowrap; text-overflow: ellipsis; }
.value { color: var(--ink); font: 0.68rem var(--font-display); white-space: nowrap; }
small { color: var(--ink-faint); }
.hold { width: 1.1rem; padding: 0; border: 0; background: none; color: var(--ink-faint); font-size: 0.7rem; cursor: pointer; }
.held .hold, .held .label { color: var(--accent-hi); }
.moved .label { color: var(--ink); }
.moved .label::after { content: " •"; color: var(--accent-hi); }
.track { position: relative; height: 0.8rem; }
input { position: absolute; inset: 0 0 0.3rem; width: 100%; height: 0.45rem; margin: 0; appearance: none; border: 1px solid var(--glass-edge); border-radius: var(--radius);
    outline: none; background: linear-gradient(90deg, var(--accent-lo) var(--fill), rgb(4 7 11 / 0.6) var(--fill)); }
input::-webkit-slider-thumb { appearance: none; width: 0.6rem; height: 0.9rem; border: 1px solid var(--edge-lit-hi); border-radius: var(--radius); background: var(--night-2); cursor: pointer; }
.band { position: absolute; bottom: 0; height: 2px; background: var(--ink-faint); pointer-events: none; }
</style>
