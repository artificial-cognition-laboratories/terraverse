<script setup lang="ts">
import { computed, ref } from "vue"
import { Knob, SearchBox } from "../kit/index.ts"
import type { LabGroup } from "../bridge/index.ts"
import type { LabHandle } from "./lab.ts"

/**
 * A lab's knobs as its library's pipeline: each group a stage, in the order the library runs them
 * (tuning.json's order), one open at a time. A stage's row says what a change to it makes again
 * (its tier) and how many of its knobs are edited; a search opens every stage it finds a knob in.
 */
const props = defineProps<{ lab: LabHandle }>()
const query = ref("")
const open = ref<string | null>(null)

const q = computed(() => query.value.trim().toLowerCase())
const found = (g: LabGroup) => q.value ? g.knobs.filter((k) => k.name.includes(q.value) || k.why.toLowerCase().includes(q.value)) : g.knobs
// (the land's parts aren't knobs: Parts.vue turns them on and off in what's shown)
const stages = computed(() => (props.lab.knobs.value?.groups ?? []).filter((g) => g.name !== "parts").map((g, i) => ({
    group: g,
    index: i + 1,
    knobs: found(g),
    tiers: [...new Set(g.knobs.map((k) => k.tier))].join(" · "),
    edited: g.knobs.filter((k) => k.value !== k.saved).length,
})).filter((s) => s.knobs.length > 0))
const opened = (name: string) => q.value !== "" || open.value === name
const toggle = (name: string) => { open.value = open.value === name ? null : name }
const short = (name: string) => name.slice(name.indexOf(".") + 1).replace(/_/g, " ")
</script>

<template>
    <div class="pipeline">
        <SearchBox v-model="query" label="Find a knob" placeholder="uplift, gullies, detail…" />
        <ol class="stages">
            <li v-for="s in stages" :key="s.group.name" class="stage" :class="{ open: opened(s.group.name), edited: s.edited > 0 }">
                <button type="button" class="row" :aria-expanded="opened(s.group.name)" @click="toggle(s.group.name)">
                    <span class="index">{{ s.index }}</span>
                    <span class="name">{{ s.group.name }}</span>
                    <span v-if="s.edited" class="count" :title="`${s.edited} edited`">{{ s.edited }}</span>
                    <span class="tier">{{ s.tiers }}</span>
                    <span class="arrow">{{ opened(s.group.name) ? "▾" : "▸" }}</span>
                </button>
                <div v-if="opened(s.group.name)" class="body">
                    <p class="why">{{ s.group.why }}</p>
                    <Knob v-for="k in s.knobs" :key="k.name" dense :label="short(k.name)" :value="k.value" :numbers="k.numbers"
                        :integer="k.kind === 'int'" :unit="k.unit" :tag="k.tier" :why="k.why"
                        :edited="k.value !== k.saved" :unbuilt="k.saved !== k.shipped"
                        @set="(text) => lab.set(k.name, text)" @reset="lab.reset(k.name)" />
                </div>
            </li>
        </ol>
    </div>
</template>

<style scoped>
.pipeline { display: flex; flex-direction: column; gap: 10px; min-width: 0; }
.stages { display: flex; flex-direction: column; gap: 2px; margin: 0; padding: 0; list-style: none; }
.stage { border: 1px solid transparent; border-radius: var(--radius); min-width: 0; }
.stage.open { border-color: var(--glass-edge); background: rgb(4 7 11 / 0.35); }
.row { display: flex; align-items: center; gap: 8px; width: 100%; padding: 5px 6px; border: 0; background: none; color: var(--ink-dim); text-align: left; cursor: pointer; }
.row:hover, .open .row { color: var(--ink); }
.index { width: 1.1rem; color: var(--ink-faint); font: 0.6rem var(--font-display); }
.name { flex: 1; min-width: 0; overflow: hidden; font: 0.68rem var(--font-display); text-transform: uppercase; white-space: nowrap; text-overflow: ellipsis; }
.edited .name { color: var(--accent-hi); }
.count { padding: 0 4px; border-radius: var(--radius); background: var(--accent-lo); color: var(--accent-hi); font: 0.55rem var(--font-display); }
.tier { color: var(--ink-faint); font: 0.52rem var(--font-display); text-transform: uppercase; white-space: nowrap; }
.arrow { color: var(--ink-faint); font-size: 0.6rem; }
.body { display: flex; flex-direction: column; gap: 2px; padding: 0 4px 6px; min-width: 0; }
.why { margin: 0 4px 4px; color: var(--ink-faint); font-size: 0.64rem; line-height: 1.35; }
</style>
