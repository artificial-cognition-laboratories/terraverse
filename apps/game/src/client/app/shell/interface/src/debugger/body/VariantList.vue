<script setup lang="ts">
/**
 * One role's variants: what ships first, then the night's candidates, best score first. Each says where it came
 * from and its numbers; the one playing is lit, the one that ships marked. Clicking one, or ↑ ↓ with the list
 * focused, plays it at once. A candidate is kept (the next bake adds it to the library) or rejected (never offered
 * again); "make default" ships the one playing.
 */
import { computed } from "vue"
import type { MotionRole, MotionVariant } from "../../bridge/index.ts"

const props = defineProps<{ role: MotionRole; saves: boolean }>()
const emit = defineEmits<{ choose: [variant: string]; makeDefault: []; keep: [variant: string]; reject: [variant: string] }>()
const shipped = computed(() => props.role.variants.filter((v) => v.score === undefined))
const candidates = computed(() => props.role.variants.filter((v) => v.score !== undefined).sort((a, b) => (b.score ?? 0) - (a.score ?? 0)))
const order = computed(() => [...shipped.value, ...candidates.value])
const step = (by: number) => {
    const at = order.value.findIndex((v) => v.id === props.role.chosen)
    const next = order.value[Math.min(order.value.length - 1, Math.max(0, at + by))]
    if (next && next.id !== props.role.chosen) emit("choose", next.id)
}
const numbers = (v: MotionVariant) =>
    v.period !== undefined
        ? `${v.pace.toFixed(2)} legs/s · ${v.period.toFixed(2)} s a stride`
        : `${v.pace.toFixed(2)} legs/s · ${(v.seconds ?? 0).toFixed(2)} s`
const groups = computed(() => [
    { title: "Ships with the game", variants: shipped.value },
    { title: `Candidates (${candidates.value.length})`, variants: candidates.value },
].filter((g) => g.variants.length))
</script>

<template>
    <section class="variants">
        <header>
            <h3>{{ role.role.replaceAll("_", " ") }}</h3>
            <p>{{ role.kind === "cycle" ? "A stride, played at the body's pace." : "A move, played once." }}
                ↑ ↓ to play each.</p>
            <button v-if="role.chosen !== role.default" class="keep" :disabled="!saves"
                :title="saves ? `Ship ${role.chosen} as ${role.role} (picks.json; bun bake:motion after)` : 'Only a source checkout keeps picks'"
                @click="emit('makeDefault')">Make {{ role.chosen }} the default</button>
        </header>
        <div tabindex="0" class="list" :aria-label="`${role.role} variants`" @keydown.up.prevent="step(-1)" @keydown.down.prevent="step(1)">
            <template v-for="g in groups" :key="g.title">
                <h4>{{ g.title }}</h4>
                <ol>
                    <li v-for="v in g.variants" :key="v.id" :class="{ on: v.id === role.chosen }" @click="v.id !== role.chosen && emit('choose', v.id)">
                        <div class="line">
                            <span class="id">{{ v.id }}</span>
                            <span v-if="v.id === role.chosen" class="tag playing">playing</span>
                            <span v-if="v.id === role.default" class="tag ships">ships</span>
                            <span v-if="v.kept" class="tag kept" title="The next bun bake:motion adds it to the library">kept</span>
                            <span v-if="v.score !== undefined" class="score" :title="`Its score: ${v.score.toFixed(2)}`">{{ Math.round(v.score * 100) }}</span>
                            <span class="numbers">{{ numbers(v) }}</span>
                        </div>
                        <p class="about">{{ v.about }}</p>
                        <p v-if="v.notes" class="notes">{{ v.notes }}</p>
                        <div v-if="v.score !== undefined && saves" class="marks">
                            <button v-if="!v.kept" @click.stop="emit('keep', v.id)">Keep</button>
                            <button v-if="v.id !== role.default" class="reject" @click.stop="emit('reject', v.id)">Reject</button>
                        </div>
                    </li>
                </ol>
            </template>
        </div>
    </section>
</template>

<style scoped>
.variants { padding: 14px 14px 0; max-width: 780px; }
header { display: grid; grid-template-columns: minmax(0, 1fr) auto; column-gap: 12px; align-items: start; margin-bottom: 8px; }
h3 { margin: 0 0 3px; font-size: 13px; font-weight: 600; color: var(--dt-ink); text-transform: capitalize; }
header p { grid-column: 1; margin: 0; font-size: 11px; color: var(--dt-dim); }
h4 { margin: 12px 0 4px; font-size: 10px; font-weight: 600; letter-spacing: 0.04em; text-transform: uppercase; color: var(--dt-faint); }
button { border: 1px solid var(--dt-chip-line); background: var(--dt-chip); color: var(--dt-dim); font: inherit; font-size: 11px;
    padding: 2px 8px; white-space: nowrap; cursor: default; }
button:hover { color: var(--dt-ink); background: var(--dt-hover); }
.keep { grid-column: 2; grid-row: 1 / span 2; border-color: var(--dt-accent); background: var(--dt-held); color: var(--dt-ink); padding: 4px 10px; }
.keep:disabled { border-color: var(--dt-chip-line); color: var(--dt-faint); background: var(--dt-chip); }
.list { outline: none; }
.list:focus-visible { box-shadow: 0 0 0 1px var(--dt-accent); }
ol { margin: 0; padding: 0; list-style: none; border-top: 1px solid var(--dt-line); }
li { padding: 7px 8px; border-bottom: 1px solid var(--dt-line); cursor: default; }
li:hover { background: var(--dt-hover); }
li.on { background: var(--dt-held); box-shadow: inset 2px 0 0 var(--dt-accent); }
.line { display: flex; align-items: baseline; gap: 8px; min-width: 0; }
.id { font-size: 12px; color: var(--dt-ink); }
.tag { font-size: 10px; padding: 0 5px; border: 1px solid var(--dt-chip-line); }
.tag.playing { color: var(--dt-ink); border-color: var(--dt-accent); }
.tag.ships, .tag.kept { color: var(--dt-dim); }
.score { font-family: var(--mono, monospace); font-size: 10px; color: var(--dt-ink); }
.numbers { margin-left: auto; font-family: var(--mono, monospace); font-size: 10px; color: var(--dt-faint); white-space: nowrap; }
.about { margin: 3px 0 0; font-size: 11px; line-height: 1.45; color: var(--dt-dim); overflow-wrap: anywhere; }
.notes { margin: 2px 0 0; font-size: 10px; color: var(--dt-warn); }
.marks { display: flex; gap: 4px; margin-top: 5px; }
.reject:hover { color: var(--dt-error); }
</style>
