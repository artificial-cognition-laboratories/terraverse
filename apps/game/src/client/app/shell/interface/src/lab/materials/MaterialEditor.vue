<script setup lang="ts">
import { computed } from "vue"
import type { MaterialsDef, MaterialsMineral } from "../../bridge"
import { Button, Dropdown, Section, Segmented, Slider } from "../../kit/index.ts"
import LogSlider from "./LogSlider.vue"

/**
 * What a material is made of, edited: its matrix (minerals by share, the shares kept summing to one when the
 * engine reads it), the size of its grains and how they lie, and what's grown through it.
 */
const props = defineProps<{ minerals: MaterialsMineral[]; fabrics: string[]; habits: string[] }>()
const def = defineModel<MaterialsDef>({ required: true })

const mineralOptions = computed(() => props.minerals.map((m) => ({ value: m.id, label: m.id.replace(/_/g, " ") })))
const colourOf = (id: string) => props.minerals.find((m) => m.id === id)?.colour ?? "#888"
const fabricOptions = computed(() => props.fabrics.map((f) => ({ value: f, label: f })))
const habitOptions = computed(() => props.habits.map((h) => ({ value: h, label: h })))
const unused = computed(() => props.minerals.find((m) => !(m.id in def.value.matrix))?.id)

function rename(from: string, to: string) {
    if (from === to || to in def.value.matrix) return
    const next: Record<string, number> = {}
    for (const [k, v] of Object.entries(def.value.matrix)) next[k === from ? to : k] = v
    def.value.matrix = next
}
function addPart() { if (unused.value) def.value.matrix[unused.value] = 0.1 }
function removePart(id: string) { if (Object.keys(def.value.matrix).length > 1) delete def.value.matrix[id] }
function addInclusion() {
    const m = props.minerals[0]
    if (!m) return
    def.value.inclusions.push({ mineral: m.id, share: 0.02, size: 20, habit: m.habit, cluster: 0.3 })
}
const total = computed(() => Object.values(def.value.matrix).reduce((a, b) => a + b, 0))
</script>

<template>
    <div class="editor">
        <Section title="matrix">
            <div v-for="(share, id) in def.matrix" :key="id" class="part">
                <span class="swatch" :style="{ background: colourOf(String(id)) }" />
                <Dropdown :model-value="String(id)" :options="mineralOptions" label="mineral" @update:model-value="rename(String(id), $event)" />
                <Slider :model-value="share" @update:model-value="def.matrix[id] = $event" label="share" :min="0.01" :max="1" :step="0.01"
                    :format="(v: number) => `${Math.round((v / total) * 100)}%`" />
                <Button size="sm" variant="ghost" @click="removePart(String(id))">×</Button>
            </div>
            <Button size="sm" :disabled="!unused" @click="addPart">Add a mineral</Button>
            <LogSlider v-model="def.grain" label="grain" :min="0.001" :max="100" unit="mm" />
            <Segmented v-model="def.fabric" :options="fabricOptions" size="sm" />
        </Section>
        <Section title="grown through it">
            <div v-for="(inc, i) in def.inclusions" :key="i" class="inclusion">
                <div class="head">
                    <span class="swatch" :style="{ background: colourOf(inc.mineral) }" />
                    <Dropdown v-model="inc.mineral" :options="mineralOptions" label="mineral" />
                    <Dropdown v-model="inc.habit" :options="habitOptions" label="habit" />
                    <Button size="sm" variant="ghost" @click="def.inclusions.splice(i, 1)">×</Button>
                </div>
                <LogSlider v-model="inc.share" label="grade" :min="0.00001" :max="0.9" />
                <LogSlider v-model="inc.size" label="size" :min="0.1" :max="1000" unit="mm" />
                <Slider v-model="inc.cluster" label="clumped" :min="0" :max="1" :step="0.01" :format="(v: number) => v.toFixed(2)" />
            </div>
            <Button size="sm" @click="addInclusion">Add an inclusion</Button>
        </Section>
    </div>
</template>

<style scoped>
.editor { display: flex; flex-direction: column; gap: 12px; min-width: 0; }
.part { display: grid; grid-template-columns: 12px minmax(0, 1fr) minmax(0, 1.2fr) auto; gap: 6px; align-items: center; }
.part > *, .head > * { min-width: 0; }
.inclusion { display: flex; flex-direction: column; gap: 4px; padding: 6px; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
.head { display: grid; grid-template-columns: 12px minmax(0, 1fr) minmax(0, 1fr) auto; gap: 6px; align-items: center; }
.swatch { width: 12px; height: 12px; border-radius: var(--radius); border: 1px solid var(--glass-edge); }
</style>
