<script setup lang="ts">
import { onBeforeUnmount, ref, watch } from "vue"
import type { BridgeHandle, LabLook } from "../bridge/index.ts"
import { Notice, Segmented, Slider, Toggle } from "../kit/index.ts"

/**
 * How the terragen lab looks at the land (planetarium/bench/look.h; sprint 180, step 1): the camera leans in as it
 * comes down (the right button leans and turns it by hand), the land in a sun of its own with shadows, drawn taller,
 * holes in it magenta. Kept in the page's storage between runs; the engine's told each change as it's made.
 */
const props = defineProps<{ bridge: BridgeHandle }>()
const KEPT = "terragen-lab:look"
const DEFAULT: LabLook = { on: true, tilt: 1.1, azimuth: 5.5, elevation: 0.45, lift: 1, relief: 1.5, shadows: true, holes: true, colour: 0, ramp: 400 }
const COLOURS = [{ value: 0, label: "Land" }, { value: 1, label: "Height" }, { value: 2, label: "Slope" }, { value: 3, label: "Rough" }] as const
const look = ref<LabLook>({ ...DEFAULT, ...kept() })
const problem = ref<string | null>(null)
const DEG = Math.PI / 180

// in degrees on the page, radians on the wire
const bearing = ref(Math.round(look.value.azimuth / DEG))
const height = ref(Math.round(look.value.elevation / DEG))
watch(bearing, (d) => { look.value = { ...look.value, azimuth: d * DEG } })
watch(height, (d) => { look.value = { ...look.value, elevation: d * DEG } })

function told() {
    localStorage.setItem(KEPT, JSON.stringify(look.value))
    props.bridge.send("lab.look", look.value).then(() => { problem.value = null }, (error: unknown) => {
        problem.value = error instanceof Error ? error.message : String(error)
    })
}
watch(look, told, { deep: true, immediate: true })
onBeforeUnmount(() => { props.bridge.send("lab.look", { ...look.value, on: false }).catch(() => undefined) })

function kept(): Partial<LabLook> {
    try { return JSON.parse(localStorage.getItem(KEPT) ?? "{}") as Partial<LabLook> } catch { return {} }
}
const times = (v: number) => `×${v.toFixed(1)}`
const degrees = (v: number) => `${v}°`
</script>

<template>
    <div class="look">
        <Toggle v-model="look.on" label="Terrain view" />
        <template v-if="look.on">
            <Segmented v-model="look.colour" :options="COLOURS" size="sm" />
            <Slider v-if="look.colour === 1" v-model="look.ramp" label="Height colours span" :min="50" :max="3000" :step="10" :format="(v) => `${v} blocks`" />
            <Slider v-model="bearing" label="Sun bearing" :min="0" :max="359" :step="1" :format="degrees" />
            <Slider v-model="height" label="Sun height" :min="2" :max="85" :step="1" :format="degrees" />
            <Slider v-model="look.lift" label="Height" :min="1" :max="5" :step="0.1" :format="times" />
            <Slider v-model="look.relief" label="Shading" :min="0.5" :max="4" :step="0.1" :format="times" />
            <Toggle v-model="look.shadows" label="Shadows" />
            <Toggle v-model="look.holes" label="Holes in magenta" />
            <p class="hint">Right drag: lean and turn</p>
        </template>
        <Notice v-if="problem" tone="danger">{{ problem }}</Notice>
    </div>
</template>

<style scoped>
.look { display: flex; flex-direction: column; gap: 10px; min-width: 0; }
.hint { margin: 0; color: var(--ink-faint); font-size: 0.7rem; }
</style>
