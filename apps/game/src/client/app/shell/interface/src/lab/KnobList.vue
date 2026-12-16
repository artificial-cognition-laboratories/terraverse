<script setup lang="ts">
import { computed, ref } from "vue"
import { Knob, SearchBox, Section } from "../kit/index.ts"
import type { LabHandle } from "./lab.ts"

/** Every knob of a lab, by group, found by name or reason. The same for every lab. */
const props = defineProps<{ lab: LabHandle }>()
const query = ref("")
const groups = computed(() => {
    const k = props.lab.knobs.value
    if (!k) return []
    const q = query.value.trim().toLowerCase()
    return k.groups.map((g) => ({
        ...g,
        knobs: q ? g.knobs.filter((n) => n.name.includes(q) || n.why.toLowerCase().includes(q)) : g.knobs,
    })).filter((g) => g.knobs.length > 0)
})
const short = (name: string) => name.slice(name.indexOf(".") + 1).replace(/_/g, " ")
</script>

<template>
    <div class="list">
        <SearchBox v-model="query" label="Find a knob" placeholder="river, lake, detail…" />
        <Section v-for="g in groups" :key="g.name" :title="g.name">
            <p class="why">{{ g.why }}</p>
            <Knob v-for="k in g.knobs" :key="k.name" :label="short(k.name)" :value="k.value" :numbers="k.numbers"
                :integer="k.kind === 'int'" :unit="k.unit" :tag="k.tier" :why="k.why"
                :edited="k.value !== k.saved" :unbuilt="k.saved !== k.shipped"
                @set="(text) => lab.set(k.name, text)" @reset="lab.reset(k.name)" />
        </Section>
    </div>
</template>

<style scoped>
.list { display: flex; flex-direction: column; gap: 16px; min-width: 0; }
.why { margin: 0; color: var(--ink-dim); font-size: 0.68rem; line-height: 1.4; }
</style>
