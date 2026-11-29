<script setup lang="ts">
/**
 * The Live tab's Spikes: every frame in the window that missed its time,
 * newest first, with what ran long in it, and over them what the spikes
 * have in common. Click one to capture it for the Flame tab.
 */
import { computed } from "vue"
import type { PerfFrame } from "../../bridge/index.ts"
import { colorOf } from "./colors.ts"
import { blamed, SPIKE, spikesOf } from "./spikes.ts"

const props = defineProps<{ frames: readonly PerfFrame[]; now: number }>()
const emit = defineEmits<{ capture: [at: number] }>()

const spikes = computed(() => spikesOf(props.frames))
const common = computed(() => blamed(spikes.value).slice(0, 6))
const ms = (v: number) => `${v.toFixed(1)} ms`
const ago = (at: number) => `${((props.now - at) / 1000).toFixed(1)} s ago`
</script>

<template>
    <div class="spikes">
        <p v-if="!spikes.length" class="none">No frame over {{ SPIKE.work_ms }} ms of work in the window.</p>
        <template v-else>
            <section class="common">
                <h4>{{ spikes.length }} spikes · most blamed</h4>
                <span v-for="c in common" :key="c.title" class="tag">
                    <i :style="{ background: colorOf(c.title) }" />{{ c.title }} <b>×{{ c.count }}</b> <em>+{{ ms(c.over / c.count) }}</em>
                </span>
            </section>
            <button v-for="s in spikes" :key="s.at" class="spike" title="Capture this moment" @click="emit('capture', s.at)">
                <span class="when">{{ ago(s.at) }}</span>
                <span class="frame">{{ ms(s.work) }}</span>
                <span class="culprits">
                    <span v-for="c in s.culprits" :key="c.title" class="tag"><i :style="{ background: colorOf(c.title) }" />{{ c.title }}
                        <em>+{{ ms(c.over) }}</em></span>
                    <span v-if="!s.culprits.length" class="faint">nothing on the main thread ran long (the GPU, a wait, or a zone not yet charted)</span>
                </span>
            </button>
        </template>
    </div>
</template>

<style scoped>
.spikes { overflow-y: auto; font-size: 12px; }
.none { margin: 0; padding: 24px 12px; color: var(--dt-faint); text-align: center; }
.common { display: flex; flex-wrap: wrap; gap: 4px 10px; padding: 8px 10px; border-bottom: 1px solid var(--dt-line); }
h4 { width: 100%; margin: 0 0 2px; color: var(--dt-dim); font-size: 11px; font-weight: normal; }
.spike { display: grid; grid-template-columns: 70px 62px minmax(0, 1fr); gap: 8px; width: 100%; padding: 4px 10px; border: 0;
    border-bottom: 1px solid var(--dt-line); background: none; color: var(--dt-ink); font: inherit; text-align: left; cursor: default; }
.spike:hover { background: var(--dt-hover); }
.when { color: var(--dt-faint); white-space: nowrap; }
.frame { color: var(--dt-error); font-family: ui-monospace, monospace; white-space: nowrap; }
.culprits { display: flex; flex-wrap: wrap; gap: 2px 10px; min-width: 0; }
.tag { display: inline-flex; align-items: center; gap: 4px; white-space: nowrap; }
.tag i { width: 8px; height: 2px; }
em { color: var(--dt-dim); font-style: normal; font-family: ui-monospace, monospace; }
b { color: var(--dt-dim); font-weight: normal; }
.faint { color: var(--dt-faint); }
</style>
