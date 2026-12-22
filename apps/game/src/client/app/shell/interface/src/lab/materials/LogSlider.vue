<script setup lang="ts">
import { computed } from "vue"
import { Slider } from "../../kit/index.ts"

/** A slider over a range that spans orders of magnitude (a share of a millionth to a half, a grain of microns to
 * centimetres): it moves in powers of ten, and shows the value as written. */
const props = defineProps<{ label: string; min: number; max: number; unit?: string }>()
const model = defineModel<number>({ required: true })
const log = computed({
    get: () => Math.log10(Math.max(props.min, model.value)),
    set: (v: number) => { model.value = Number((10 ** v).toPrecision(3)) },
})
const format = (v: number) => `${Number((10 ** v).toPrecision(3))}${props.unit ? ` ${props.unit}` : ""}`
</script>

<template>
    <Slider v-model="log" :label="label" :min="Math.log10(min)" :max="Math.log10(max)" :step="0.01" :format="format" />
</template>
