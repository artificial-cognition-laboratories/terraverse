<script setup lang="ts">
import { ref, watch } from "vue"

/**
 * One tuning constant (a lab's knob): a slider over its range and its value as text, which takes
 * anything the engine reads (`1/160`, `0.8`, `3`). It never assumes a value: it shows `value`, and
 * asks for a change with `set` (on release, Enter or leaving the text); the engine answers with the
 * new value or a refusal. `edited`: unlike what's saved; `unbuilt`: saved, unlike what's built.
 */
const props = defineProps<{
    label: string
    value: string
    numbers: { value: number; min: number; max: number }
    integer: boolean
    unit: string
    tag: string
    why: string
    edited: boolean
    unbuilt: boolean
    /** Its reason only on hover, not under it: a long list of knobs (the terragen lab's pipeline). */
    dense?: boolean
}>()
const emit = defineEmits<{ set: [text: string]; reset: [] }>()

const dragged = ref(props.numbers.value)
const text = ref(props.value)
watch(() => props.value, (v) => { text.value = v; dragged.value = props.numbers.value })

// a slider's number as text: an integer, or a decimal to four places, its trailing zeros dropped
const written = (n: number) => props.integer ? String(Math.round(n)) : n.toFixed(4).replace(/\.?0+$/, "")
const step = props.integer ? 1 : (props.numbers.max - props.numbers.min) / 400
const fill = () => ((dragged.value - props.numbers.min) / (props.numbers.max - props.numbers.min)) * 100
function commit() { if (text.value.trim() !== props.value) emit("set", text.value.trim()) }
</script>

<template>
    <div class="knob" :class="{ edited: edited, dense: dense }">
        <div class="head">
            <span class="label" :title="why">{{ label }}</span>
            <span v-if="unbuilt" class="mark" title="saved, not built yet">saved</span>
            <span class="tag">{{ tag }}</span>
            <button v-if="edited" class="reset" title="back to what's saved" @click="emit('reset')">↺</button>
        </div>
        <div class="row">
            <input v-model.number="dragged" class="range" type="range" :min="numbers.min" :max="numbers.max" :step="step"
                :style="{ '--fill': `${fill()}%` }" @change="emit('set', written(dragged))">
            <input v-model="text" class="text" spellcheck="false" @keydown.enter="commit" @blur="commit">
            <span class="unit" :title="unit">{{ unit }}</span>
        </div>
        <p v-if="!dense" class="why">{{ why }}</p>
    </div>
</template>

<style scoped>
.knob { display: flex; flex-direction: column; gap: 4px; min-width: 0; padding: 6px 8px; border: 1px solid transparent; border-radius: var(--radius); }
.knob.dense { gap: 2px; padding: 3px 6px; }
.knob.edited { border-color: var(--edge-lit-hi); background: var(--glass-lit); }
.head { display: flex; align-items: center; gap: 6px; min-width: 0; }
.label { overflow: hidden; color: var(--ink); font-size: 0.78rem; white-space: nowrap; text-overflow: ellipsis; }
.mark { color: var(--warn); font: 0.55rem var(--font-display); text-transform: uppercase; }
.tag { margin-left: auto; color: var(--ink-faint); font: 0.55rem var(--font-display); text-transform: uppercase; white-space: nowrap; }
.reset { padding: 0 4px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass); color: var(--ink-dim); }
.reset:hover { color: var(--accent-hi); }
.row { display: grid; grid-template-columns: minmax(0, 1fr) 5.5rem 4.5rem; align-items: center; gap: 6px; }
.range { appearance: none; height: 0.5rem; margin: 0; border: 1px solid var(--glass-edge); border-radius: var(--radius); outline: none;
    background: linear-gradient(90deg, var(--accent-lo) var(--fill), rgb(4 7 11 / 0.6) var(--fill)); }
.range::-webkit-slider-thumb { appearance: none; width: 0.6rem; height: 1rem; border: 1px solid var(--edge-lit-hi); border-radius: var(--radius); background: var(--night-2); cursor: pointer; }
.text { min-width: 0; height: 1.6rem; padding: 0 0.4rem; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(4 7 11 / 0.6); outline: none; font-size: 0.72rem; }
.text:focus { border-color: var(--edge-lit-hi); }
.unit { overflow: hidden; color: var(--ink-faint); font-size: 0.62rem; white-space: nowrap; text-overflow: ellipsis; }
.why { margin: 0; color: var(--ink-faint); font-size: 0.66rem; line-height: 1.35; }
</style>
