<script setup lang="ts">
// The end of a match (sprint 187): how far you got, and when the next begins.
import { onBeforeUnmount, ref } from "vue"

const props = defineProps<{ survived: number; kills: number; points: number; next: number }>()

// (counted here from what it was sent: the server starts the match whatever this shows)
const left = ref(props.next)
const tick = setInterval(() => { left.value = Math.max(0, left.value - 1) }, 1000)
onBeforeUnmount(() => clearInterval(tick))
</script>

<template>
    <Panel title="Overrun">
        <div class="overrun">
            <Readout :items="[
                { label: 'Rounds survived', value: String(survived), lit: true },
                { label: 'Kills', value: String(kills) },
                { label: 'Your points', value: String(points) },
            ]" />
            <p class="next">A new match in {{ left }}…</p>
        </div>
    </Panel>
</template>

<style scoped>
.overrun { display: grid; gap: 0.8rem; justify-items: center; min-width: 22rem; }
.next { margin: 0; color: var(--ink-dim); font: 0.85rem var(--font); }
</style>
