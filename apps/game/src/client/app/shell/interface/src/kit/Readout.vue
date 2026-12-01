<script setup lang="ts">
/** Live numbers on a strip of glass, each over its label: an instrument's face (flight's speed and orbit). */
defineProps<{ items: readonly { label: string; value: string; lit?: boolean }[] }>()
</script>

<template>
    <div class="readout">
        <div v-for="item in items" :key="item.label" class="item">
            <strong :class="{ lit: item.lit }">{{ item.value }}</strong>
            <span>{{ item.label }}</span>
        </div>
    </div>
</template>

<style scoped>
.readout {
    display: flex;
    background: var(--glass);
    border: 1px solid var(--glass-edge);
    border-radius: var(--radius);
    box-shadow: var(--sheen);
}
.item { display: grid; justify-items: center; gap: 0.1rem; min-width: 0; padding: 0.35rem 0.8rem; }
.item + .item { border-left: 1px solid var(--glass-edge); }
strong { color: var(--ink); font: 600 0.9rem/1.2 var(--font); white-space: nowrap; font-variant-numeric: tabular-nums; }
strong.lit { color: var(--accent-hi); }
span { color: var(--ink-faint); font: 0.6rem/1 var(--font-display); text-transform: uppercase; white-space: nowrap; }
</style>
