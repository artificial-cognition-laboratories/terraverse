<script setup lang="ts">
// The player's points (sprint 187): Holdout's first piece of its own. What they just earned rises beside
// it for a moment, so a kill reads without looking away from the window.
import { computed, ref, watch } from "vue"

const props = defineProps<{ points: number }>()

const gained = ref<{ n: number; amount: number } | null>(null)
let shown = 0
watch(() => props.points, (now, before) => {
    if (before === undefined || now <= before) return
    const n = ++shown
    gained.value = { n: n, amount: now - before }
    setTimeout(() => { if (gained.value?.n === n) gained.value = null }, 1200)
})
const items = computed(() => [{ label: "Points", value: String(props.points), lit: gained.value !== null }])
</script>

<template>
    <div class="points">
        <Readout :items="items" />
        <span v-if="gained" :key="gained.n" class="gained">+{{ gained.amount }}</span>
    </div>
</template>

<style scoped>
.points { display: flex; align-items: center; gap: 0.5rem; padding: 0 2rem 0 0; }
.gained { color: var(--accent-hi); font: 0.9rem var(--font-display); animation: rise 1.2s ease-out forwards; }
@keyframes rise { from { opacity: 1; transform: translateY(0); } to { opacity: 0; transform: translateY(-0.8rem); } }
</style>
