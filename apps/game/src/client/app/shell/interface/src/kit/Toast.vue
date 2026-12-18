<script setup lang="ts">
/** A line over the game for a moment: shown, then gone after `seconds` (one CSS fade, no repaint loop). */
defineProps<{ text: string; seconds: number }>()
</script>

<template>
    <div class="toast" :style="{ animationDuration: `${seconds}s` }">{{ text }}</div>
</template>

<style scoped>
.toast {
    padding: 0.4rem 0.9rem;
    background: var(--glass);
    border: 1px solid var(--glass-edge);
    border-radius: var(--radius);
    box-shadow: var(--sheen);
    color: var(--ink);
    font: 0.8rem/1.3 var(--font);
    max-width: 32rem;
    min-width: 0;
    text-align: center;
    animation: toast linear forwards;
}
@keyframes toast {
    0%, 85% { opacity: 1; }
    100% { opacity: 0; }
}
</style>
