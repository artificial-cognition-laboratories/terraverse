<script setup lang="ts">
import { computed, ref, watch } from "vue"
import { Button, Dropdown, Field, SearchBox, Section, Segmented } from "../../kit/index.ts"
import GeneRow from "../common/GeneRow.vue"
import SitePanel from "./SitePanel.vue"
import type { FloragenHandle } from "./floragen.ts"

/** The bench's left side: start from a preset, roll, and every gene (or the site, or its life) by hand. */
const props = defineProps<{ lab: FloragenHandle; moved: string[] }>()
const s = computed(() => props.lab.state.value)
const tab = ref<"genes" | "site">("genes")
const tabs = [{ value: "genes" as const, label: "Genes" }, { value: "site" as const, label: "Site and life" }]
const preset = ref("0")
const presets = computed(() => (s.value?.presets ?? []).map((p, i) => ({ value: String(i), label: `${p.label} · ${p.group}` })))
watch(() => s.value?.preset, (id) => {
    const at = (s.value?.presets ?? []).findIndex((p) => p.id === id)
    if (at >= 0) preset.value = String(at)
}, { immediate: true })
const seed = ref("1")
const query = ref("")
const groups = computed(() => {
    const q = query.value.trim().toLowerCase()
    const genes = (s.value?.genes ?? []).filter((g) => !q || g.label.toLowerCase().includes(q) || g.id.includes(q))
    return [...new Set(genes.map((g) => g.group))].map((group) => ({ group: group, genes: genes.filter((g) => g.group === group) }))
})
function start() {
    const n = Number.parseInt(seed.value, 10)
    props.lab.move("floragen.start", { preset: Number(preset.value), seed: Number.isFinite(n) && n >= 0 ? n : 1 })
}
function another() {
    seed.value = String(Math.floor(Math.random() * 1e6))
    start()
}
</script>

<template>
    <div class="panel-body">
        <Section title="Start from">
            <Dropdown v-model="preset" :options="presets" label="Preset" />
            <div class="line">
                <Field v-model="seed" label="Seed" mono class="seed" />
                <Button size="sm" @click="start">Start</Button>
                <Button size="sm" @click="another">New seed</Button>
            </div>
        </Section>
        <Section title="Move" :hint="s ? `${s.back} to take back` : ''">
            <div class="line">
                <Button size="sm" @click="lab.move('floragen.roll', { how: 'kind' })">Roll in its kind</Button>
                <Button size="sm" @click="lab.move('floragen.roll', { how: 'anywhere' })">Roll anywhere</Button>
                <Button size="sm" :disabled="!s || s.back === 0" @click="lab.move('floragen.back', {})">Back</Button>
            </div>
            <p class="hint">Held genes (■) stay through rolls and neighbours. The bar under a slider is its preset's range.</p>
            <button v-if="s" type="button" class="colours" :class="{ held: s.coloursHeld }" @click="lab.move('floragen.hold', { id: 'colours', held: !s.coloursHeld })">
                {{ s.coloursHeld ? "■" : "□" }} Colours
                <span class="swatch" :style="{ background: s.specimen.lineage.colours.leaf }" />
                <span class="swatch" :style="{ background: s.specimen.lineage.colours.bark }" />
                <span class="swatch" :style="{ background: s.specimen.lineage.colours.bloom }" />
                <span class="swatch" :style="{ background: s.specimen.lineage.colours.fruit }" />
            </button>
        </Section>
        <Segmented v-model="tab" :options="tabs" size="sm" />
        <template v-if="tab === 'genes'">
            <SearchBox v-model="query" label="Find a gene" placeholder="height, leaf, fruit…" />
            <Section v-for="g in groups" :key="g.group" :title="g.group">
                <GeneRow v-for="gene in g.genes" :key="gene.id" :gene="gene" :moved="moved.includes(gene.id)"
                    @set="(v) => lab.move('floragen.gene', { id: gene.id, value: v })"
                    @hold="(held) => lab.move('floragen.hold', { id: gene.id, held: held })" />
            </Section>
        </template>
        <SitePanel v-else :lab="lab" />
    </div>
</template>

<style scoped>
.panel-body { display: flex; flex-direction: column; gap: 16px; min-width: 0; }
.line { display: flex; align-items: flex-end; gap: 6px; flex-wrap: wrap; }
.seed { width: 7rem; }
.hint { margin: 0; color: var(--ink-faint); font-size: 0.68rem; line-height: 1.4; }
.colours { display: flex; align-items: center; gap: 4px; padding: 0; border: 0; background: none; color: var(--ink-dim); font-size: 0.74rem; cursor: pointer; }
.colours.held { color: var(--accent-hi); }
.swatch { display: inline-block; width: 12px; height: 12px; border: 1px solid var(--glass-edge); }
</style>
