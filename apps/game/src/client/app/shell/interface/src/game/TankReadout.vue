<script setup lang="ts">
import { computed } from "vue"
import type { UiValues } from "../bridge"
import { Meter } from "../kit"
import { useStore } from "./store"

/**
 * A spout held (sprint 189): the spout, and its tank as litres of what it pours. Empty, it says R by the liquid. As
 * the server tells it: nothing's counted here.
 */
const props = defineProps<{ held: UiValues["arms.spout"] }>()
const store = useStore()

const info = computed(() => store.items[props.held.spout] ?? null)
const LOW = 0.2 // of a tank: little enough to warn
const tone = computed(() => props.held.litres <= 0 ? "danger" : props.held.litres <= props.held.tank * LOW ? "warn" : "ok")
const label = computed(() => props.held.litres <= 0 ? "Empty: R by its liquid" : `${props.held.litres.toFixed(1)} of ${props.held.tank} L`)
</script>

<template>
    <div class="tank">
        <div class="spout">
            <img v-if="info?.icon" :src="info.icon" alt="" draggable="false">
            <span class="name">{{ info?.description ?? held.spout }}</span>
        </div>
        <Meter :value="held.litres" :max="held.tank" :label="label" :tone="tone" />
    </div>
</template>

<style scoped>
.tank {
    display: grid;
    gap: 0.4rem;
    min-width: 12rem;
    padding: 0.5rem 0.7rem 0.55rem;
    background: var(--glass);
    border: 1px solid var(--glass-edge);
    border-radius: var(--radius);
    box-shadow: var(--sheen);
}
.spout { display: flex; align-items: center; gap: 0.45rem; min-width: 0; }
.spout img { width: 1.6rem; height: 1.6rem; image-rendering: pixelated; }
.name { color: var(--ink-dim); font: 0.6rem/1 var(--font-display); text-transform: uppercase; white-space: nowrap; }
</style>
