<script setup lang="ts">
/**
 * What your figure is doing as it was last posed: how it's held and going, the recorded strides it's between and
 * how much of each (the role picked in the list lit), its feet, its head's shake against a person's, and the move
 * it's playing. Nothing outside a world.
 */
import { computed } from "vue"
import type { FigureInspector } from "../../bridge/index.ts"
import Details, { type DetailSection } from "../kit/Details.vue"

const props = defineProps<{ figure: FigureInspector | null; picked: string | null }>()
const percent = (x: number) => `${Math.round(x * 100)}%`
const sections = computed<DetailSection[]>(() => {
    const f = props.figure
    if (!f || !f.shown) return []
    return [{
        title: "Now",
        about: "Your figure as it was last posed, a few times a second.",
        rows: [
            { name: "Held", value: `${f.stance}${f.airborne ? ", in the air" : ""}` },
            { name: "Going", value: `${f.pace.toFixed(2)} nodes/s`, mono: true },
            { name: "Recorded strides", note: "how much of what's drawn", value: percent(f.strideShare), mono: true },
            { name: "Feet down", value: `${f.planted[0] ? "right" : "–"} · ${f.planted[1] ? "left" : "–"}` },
            { name: "Head shake", note: "over a person's, at this pace", value: f.strideShare > 0 ? `${f.headShake.toFixed(2)}×` : "–", mono: true },
            { name: "Move", value: f.playing ? `${f.playing.replaceAll("_", " ")} (${percent(f.moveShare)})` : "none" },
        ],
    }]
})
const blend = computed(() => (props.figure && props.figure.shown ? props.figure.blend : []))
</script>

<template>
    <div class="now">
        <template v-if="figure && figure.shown">
            <Details :sections="sections" />
            <section class="blend">
                <h3>Between</h3>
                <p v-if="!blend.length" class="none">No recorded stride: it's standing, or something else has the body.</p>
                <div v-for="b in blend" :key="b.role" class="bar" :class="{ lit: b.role === picked }">
                    <span class="role">{{ b.role.replaceAll("_", " ") }}</span>
                    <span class="track"><span class="fill" :style="{ width: percent(b.weight) }" /></span>
                    <span class="weight">{{ percent(b.weight) }}</span>
                </div>
            </section>
        </template>
        <p v-else class="none out">Your figure shows here while you're in a world.</p>
    </div>
</template>

<style scoped>
.now { border-top: 1px solid var(--dt-line); margin-top: 16px; }
.blend { max-width: 780px; padding: 0 14px 16px; }
h3 { margin: 0 0 6px; font-size: 13px; font-weight: 600; color: var(--dt-ink); }
.bar { display: grid; grid-template-columns: 120px minmax(0, 1fr) 44px; gap: 10px; align-items: center; padding: 3px 0; font-size: 11px; color: var(--dt-dim); }
.bar.lit { color: var(--dt-ink); }
.role { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.track { height: 6px; background: var(--dt-chip); border: 1px solid var(--dt-chip-line); }
.fill { display: block; height: 100%; background: var(--dt-dim); }
.bar.lit .fill { background: var(--dt-accent); }
.weight { text-align: right; font-family: var(--mono, monospace); font-size: 10px; }
.none { margin: 0; font-size: 11px; color: var(--dt-faint); }
.out { margin: 14px; }
</style>
