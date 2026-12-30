<script setup lang="ts">
/**
 * Down a gun's scope (sprint 208): the view through its glass, everything round it dark, and its reticle: fine hairs
 * meeting where the shot goes, thick toward the edge so the eye finds the middle, a dot each drop below it.
 */
defineProps<{ zoom: number }>()
</script>

<template>
    <div class="scope">
        <svg viewBox="-100 -100 200 200" aria-hidden="true">
            <g class="posts"><path d="M-100 0H-38M38 0H100M0 100V38" /></g>
            <g class="hairs"><path d="M-38 0H-1.5M1.5 0H38M0 38V1.5M0 -100V-1.5" /></g>
            <circle v-for="y in [8, 16, 24, 32]" :key="y" cx="0" :cy="y" r="0.55" />
            <circle class="edge" cx="0" cy="0" r="99" />
        </svg>
        <span class="zoom">{{ zoom }}×</span>
    </div>
</template>

<style scoped>
.scope {
    position: fixed;
    inset: 0;
    display: grid;
    place-items: center;
    background: radial-gradient(circle at center, transparent 0 44vh, rgb(0 0 0 / 0.55) 46vh, #000 47.5vh);
}
svg { grid-area: 1 / 1; width: 95vh; height: 95vh; }
path { fill: none; stroke: #0a0c0e; }
.posts path { stroke-width: 1.4; }
.hairs path { stroke-width: 0.3; }
circle { fill: #0a0c0e; }
.edge { fill: none; stroke: #000; stroke-width: 2; }
.zoom { grid-area: 1 / 1; align-self: end; margin-bottom: 6vh; color: var(--ink-faint); font: 0.6rem/1 var(--font-display); }
</style>
