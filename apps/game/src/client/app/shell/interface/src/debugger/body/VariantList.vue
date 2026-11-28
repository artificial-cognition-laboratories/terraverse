<script setup lang="ts">
/**
 * One role's variants: each with where it came from and its numbers, the one playing lit, the one that ships
 * marked. Clicking one, or ↑ ↓ with the list focused, plays it at once; "make default" keeps the one playing.
 */
import { computed } from "vue"
import type { MotionRole } from "../../bridge/index.ts"

const props = defineProps<{ role: MotionRole; saves: boolean }>()
const emit = defineEmits<{ choose: [variant: string]; makeDefault: [] }>()
const at = computed(() => props.role.variants.findIndex((v) => v.id === props.role.chosen))
const step = (by: number) => {
    const next = props.role.variants[Math.min(props.role.variants.length - 1, Math.max(0, at.value + by))]
    if (next && next.id !== props.role.chosen) emit("choose", next.id)
}
const numbers = (v: MotionRole["variants"][number]) =>
    v.period !== undefined
        ? `${v.pace.toFixed(2)} legs/s · ${v.period.toFixed(2)} s a stride`
        : `${v.pace.toFixed(2)} legs/s · ${(v.seconds ?? 0).toFixed(2)} s`
</script>

<template>
    <section class="variants">
        <header>
            <h3>{{ role.role.replaceAll("_", " ") }}</h3>
            <p>{{ role.kind === "cycle" ? "A stride, played at the body's pace." : "A move, played once." }}
                {{ role.variants.length }} variant{{ role.variants.length === 1 ? "" : "s" }}.</p>
            <button v-if="role.chosen !== role.default" class="keep" :disabled="!saves"
                :title="saves ? `Ship ${role.chosen} as ${role.role} (picks.json; bun bake:motion after)` : 'Only a source checkout keeps picks'"
                @click="emit('makeDefault')">Make {{ role.chosen }} the default</button>
        </header>
        <ol tabindex="0" :aria-label="`${role.role} variants`" @keydown.up.prevent="step(-1)" @keydown.down.prevent="step(1)">
            <li v-for="v in role.variants" :key="v.id" :class="{ on: v.id === role.chosen }" @click="v.id !== role.chosen && emit('choose', v.id)">
                <div class="line">
                    <span class="id">{{ v.id }}</span>
                    <span v-if="v.id === role.chosen" class="tag playing">playing</span>
                    <span v-if="v.id === role.default" class="tag ships">ships</span>
                    <span class="numbers">{{ numbers(v) }}</span>
                </div>
                <p class="about">{{ v.about }}</p>
            </li>
        </ol>
    </section>
</template>

<style scoped>
.variants { padding: 14px 14px 0; max-width: 780px; }
header { display: grid; grid-template-columns: minmax(0, 1fr) auto; column-gap: 12px; align-items: start; margin-bottom: 8px; }
h3 { margin: 0 0 3px; font-size: 13px; font-weight: 600; color: var(--dt-ink); text-transform: capitalize; }
header p { grid-column: 1; margin: 0; font-size: 11px; color: var(--dt-dim); }
.keep { grid-column: 2; grid-row: 1 / span 2; border: 1px solid var(--dt-accent); background: var(--dt-held); color: var(--dt-ink);
    font: inherit; font-size: 11px; padding: 4px 10px; white-space: nowrap; cursor: default; }
.keep:disabled { border-color: var(--dt-chip-line); color: var(--dt-faint); background: var(--dt-chip); }
ol { margin: 0; padding: 0; list-style: none; outline: none; border-top: 1px solid var(--dt-line); }
ol:focus-visible { box-shadow: 0 0 0 1px var(--dt-accent); }
li { padding: 7px 8px; border-bottom: 1px solid var(--dt-line); cursor: default; }
li:hover { background: var(--dt-hover); }
li.on { background: var(--dt-held); box-shadow: inset 2px 0 0 var(--dt-accent); }
.line { display: flex; align-items: baseline; gap: 8px; min-width: 0; }
.id { font-size: 12px; color: var(--dt-ink); }
.tag { font-size: 10px; padding: 0 5px; border: 1px solid var(--dt-chip-line); }
.tag.playing { color: var(--dt-ink); border-color: var(--dt-accent); }
.tag.ships { color: var(--dt-dim); }
.numbers { margin-left: auto; font-family: var(--mono, monospace); font-size: 10px; color: var(--dt-faint); white-space: nowrap; }
.about { margin: 3px 0 0; font-size: 11px; line-height: 1.45; color: var(--dt-dim); overflow-wrap: anywhere; }
</style>
