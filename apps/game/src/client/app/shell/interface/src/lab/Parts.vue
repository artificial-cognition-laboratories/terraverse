<script setup lang="ts">
import { computed } from "vue"
import { Button, Toggle } from "../kit/index.ts"
import type { LabHandle } from "./lab.ts"

/**
 * The land's parts, each on or off (terragen's tuning group `parts`; sprint 180, step 2): solo one to see what it
 * adds, or the pipeline up to it. Only in what's shown: they ride with the body the page asks for, never a knob
 * edited or saved. `off` is the parts turned off, the page's.
 */
const props = defineProps<{ lab: LabHandle }>()
const off = defineModel<string[]>({ required: true })
const parts = computed(() => props.lab.knobs.value?.groups.find((g) => g.name === "parts")?.knobs.map((k) => ({
    name: k.name.slice("parts.".length), why: k.why,
})) ?? [])
const on = (name: string) => !off.value.includes(name)
function set(name: string, value: boolean) {
    off.value = value ? off.value.filter((n) => n !== name) : [...off.value, name]
}
// this part alone on (the smooth surface under it, always there)
function solo(name: string) { off.value = parts.value.map((p) => p.name).filter((n) => n !== name) }
</script>

<template>
    <div class="parts">
        <div v-for="p in parts" :key="p.name" class="row" :title="p.why">
            <Toggle :model-value="on(p.name)" :label="p.name" @update:model-value="(v: boolean) => set(p.name, v)" />
            <Button size="sm" @click="solo(p.name)">solo</Button>
        </div>
        <Button v-if="off.length" size="sm" @click="off = []">all on</Button>
    </div>
</template>

<style scoped>
.parts { display: flex; flex-direction: column; gap: 4px; min-width: 0; }
.row { display: flex; align-items: center; gap: 6px; min-width: 0; }
.row > :first-child { flex: 1; min-width: 0; }
</style>
