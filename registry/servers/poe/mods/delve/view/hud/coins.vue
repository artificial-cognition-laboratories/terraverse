<script setup lang="ts">
// Coin (sprint 195): the hero's purse, top left, and what they just got rising beside it for a moment.
import { ref, watch } from "vue"
import Pixels from "../parts/Pixels.vue"
import { COIN } from "../parts/glyphs"

const props = defineProps<{ coins: number }>()

const gained = ref<{ n: number; amount: number } | null>(null)
let shown = 0
watch(() => props.coins, (now, before) => {
    if (before === undefined || now === before) return
    const n = ++shown
    gained.value = { n: n, amount: now - before }
    setTimeout(() => { if (gained.value?.n === n) gained.value = null }, 1400)
})
</script>

<template>
    <div class="coins">
        <Pixels :rows="COIN.rows" :palette="COIN.palette" size="1.3rem" />
        <span class="count">{{ coins }}</span>
        <span v-if="gained" :key="gained.n" class="gained" :class="{ lost: gained.amount < 0 }">
            {{ gained.amount > 0 ? "+" : "" }}{{ gained.amount }}
        </span>
    </div>
</template>

<style scoped>
.coins {
    display: flex; align-items: center; gap: 0.45rem; padding: 0.35rem 0.7rem 0.35rem 0.5rem;
    background: var(--glass); border: 1px solid var(--glass-edge); border-radius: var(--radius);
}
.count { color: #f3d77a; font: 0.95rem var(--font-display); text-shadow: 0 1px 0 #000; }
.gained { color: #f3d77a; font: 0.75rem var(--font-display); animation: rise 1.4s ease-out forwards; }
.gained.lost { color: #e05a5a; }
@keyframes rise { from { opacity: 1; transform: translateY(0); } to { opacity: 0; transform: translateY(-0.8rem); } }
</style>
