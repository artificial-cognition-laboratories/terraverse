<script setup lang="ts">
// The round, and how many of it are left (sprint 187). A new round rises over the yard for a moment,
// big enough to read without looking away from the window you're holding.
import { ref, watch } from "vue"

const props = defineProps<{ round: number; left: number }>()

const banner = ref<number | null>(null)
watch(() => props.round, (now, before) => {
    if (before === undefined || now <= before) return
    banner.value = now
    setTimeout(() => { if (banner.value === now) banner.value = null }, 2600)
})
</script>

<template>
    <div class="round">
        <Readout :items="[{ label: 'Round', value: String(round) }, { label: 'Left', value: String(left), lit: left > 0 }]" />
        <p v-if="banner !== null" :key="banner" class="banner">Round {{ banner }}</p>
    </div>
</template>

<style scoped>
.round { display: grid; justify-items: center; gap: 1.5rem; padding: 0 1rem 1rem; }
.banner {
    margin: 0;
    color: var(--accent-hi);
    font: 2.6rem var(--font-display);
    text-shadow: 0 2px 6px rgb(0 0 0 / 0.6);
    animation: rise 2.6s ease-out forwards;
}
@keyframes rise {
    0% { opacity: 0; transform: translateY(0.6rem) scale(0.9); }
    15% { opacity: 1; transform: translateY(0) scale(1); }
    75% { opacity: 1; }
    100% { opacity: 0; transform: translateY(-0.6rem); }
}
</style>
