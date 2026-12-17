<script setup lang="ts">
import { computed } from "vue"
import type { LabReading } from "../bridge/index.ts"

/** The terragen lab's land under the mouse (lab/inspect.ts): its height, what each part adds, the grid cell under it. */
const props = defineProps<{ reading: LabReading | null }>()
const blocks = (v: number) => `${v >= 0 ? "" : "−"}${Math.abs(v).toFixed(1)}`
const signed = (v: number) => `${v > 0 ? "+" : v < 0 ? "−" : ""}${Math.abs(v).toFixed(1)}`
const parts = computed(() => Object.entries(props.reading?.parts ?? {}).filter(([, v]) => Math.abs(v) >= 0.05))
</script>

<template>
    <div v-if="reading" class="readout">
        <div class="big">{{ blocks(reading.height) }} <span class="unit">blocks</span><span v-if="reading.water !== null" class="unit"> · water at {{ reading.water }}</span></div>
        <dl>
            <template v-for="[name, v] in parts" :key="name">
                <dt>{{ name }}</dt><dd :class="{ up: v > 0, down: v < 0 }">{{ signed(v) }}</dd>
            </template>
            <dt class="gap">cell</dt><dd class="gap">{{ reading.cell.index }}</dd>
            <dt>setting</dt><dd>{{ reading.cell.setting }}</dd>
            <dt>province</dt><dd>{{ reading.cell.province }}</dd>
            <dt>raised</dt><dd>{{ blocks(reading.cell.raised) }}</dd>
            <dt>worn</dt><dd>{{ blocks(reading.cell.worn) }}</dd>
            <dt>belt</dt><dd>{{ reading.cell.belt.toFixed(2) }}</dd>
            <dt>oldness</dt><dd>{{ reading.cell.oldness.toFixed(2) }}</dd>
            <dt>rain</dt><dd>{{ reading.cell.rain.toFixed(2) }}</dd>
        </dl>
    </div>
    <p v-else class="none">Point at the land</p>
</template>

<style scoped>
.readout { display: flex; flex-direction: column; gap: 6px; min-width: 0; }
.big { color: var(--ink); font: 1rem var(--font-display); }
.unit { color: var(--ink-faint); font: 0.7rem var(--font-sans); }
dl { display: grid; grid-template-columns: minmax(0, 1fr) auto; gap: 2px 8px; margin: 0; font: 0.72rem var(--font-mono); }
dt { min-width: 0; color: var(--ink-faint); }
dd { margin: 0; color: var(--ink-dim); text-align: right; }
.up { color: #8fd18f; }
.down { color: #e39a7a; }
.gap { margin-top: 6px; }
.none { margin: 0; color: var(--ink-faint); font-size: 0.7rem; }
</style>
