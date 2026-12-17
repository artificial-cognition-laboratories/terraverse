<script setup lang="ts">
import { computed, ref, watch } from "vue"
import { Button, Dropdown, SearchBox, Section } from "../../kit/index.ts"
import GeneRow from "../common/GeneRow.vue"
import type { FaunagenCoatPart } from "../../bridge/faunagen"
import type { FaunagenHandle } from "./faunagen.ts"

/** The bench's left side: start from a preset, roll, every gene by hand, and the coat's colours. */
const props = defineProps<{ lab: FaunagenHandle; moved: string[] }>()
const s = computed(() => props.lab.state.value)
const preset = ref("")
const presets = computed(() => (s.value?.presets ?? []).map((p) => ({ value: p.id, label: `${p.id} · ${p.plan}` })))
watch(() => s.value?.preset, (id) => { if (id) preset.value = id }, { immediate: true })
const query = ref("")
const groups = computed(() => {
    const q = query.value.trim().toLowerCase()
    const genes = (s.value?.genes ?? []).filter((g) => !q || g.label.toLowerCase().includes(q) || g.id.includes(q) || g.word.includes(q))
    return [...new Set(genes.map((g) => g.group))].map((group) => ({ group: group, genes: genes.filter((g) => g.group === group) }))
})
const COAT: FaunagenCoatPart[] = ["back", "belly", "legs", "face", "feet"]
function colour(part: FaunagenCoatPart, event: Event) {
    props.lab.move("faunagen.coat", { part: part, colour: (event.target as HTMLInputElement).value })
}
</script>

<template>
    <div class="panel-body">
        <Section title="Start from">
            <div class="line">
                <Dropdown v-model="preset" :options="presets" label="Preset" class="grow" />
                <Button size="sm" @click="lab.move('faunagen.start', { preset: preset })">Start</Button>
            </div>
        </Section>
        <Section title="Move" :hint="s ? `${s.back} to take back` : ''">
            <div class="line">
                <Button size="sm" @click="lab.move('faunagen.roll', { how: 'kind' })">Roll in its kind</Button>
                <Button size="sm" @click="lab.move('faunagen.roll', { how: 'anywhere' })">Roll anywhere</Button>
                <Button size="sm" :disabled="!s || s.back === 0" @click="lab.move('faunagen.back', {})">Back</Button>
            </div>
            <p class="hint">Held genes (■) stay through rolls and neighbours. The bar under a slider is its preset's kind.</p>
        </Section>
        <Section v-if="s" title="Coat">
            <div class="coat">
                <button type="button" class="hold" :class="{ held: s.coatHeld }" @click="lab.move('faunagen.hold', { id: 'coat', held: !s.coatHeld })">
                    {{ s.coatHeld ? "■" : "□" }}
                </button>
                <label v-for="part in COAT" :key="part" class="swatch" :title="part">
                    <input type="color" :value="s.specimen.coat[part]" @change="colour(part, $event)">
                    <span>{{ part }}</span>
                </label>
            </div>
        </Section>
        <SearchBox v-model="query" label="Find a gene" placeholder="legs, ears, tail…" />
        <Section v-for="g in groups" :key="g.group" :title="g.group">
            <GeneRow v-for="gene in g.genes" :key="gene.id" :gene="gene" :moved="moved.includes(gene.id)" :title="gene.word"
                @set="(v) => lab.move('faunagen.gene', { id: gene.id, value: v })"
                @hold="(held) => lab.move('faunagen.hold', { id: gene.id, held: held })" />
        </Section>
    </div>
</template>

<style scoped>
.panel-body { display: flex; flex-direction: column; gap: 16px; min-width: 0; }
.line { display: flex; align-items: flex-end; gap: 6px; flex-wrap: wrap; }
.grow { flex: 1; min-width: 0; }
.hint { margin: 0; color: var(--ink-faint); font-size: 0.68rem; line-height: 1.4; }
.coat { display: flex; align-items: center; gap: 8px; flex-wrap: wrap; }
.hold { padding: 0; border: 0; background: none; color: var(--ink-faint); font-size: 0.74rem; cursor: pointer; }
.hold.held { color: var(--accent-hi); }
.swatch { display: flex; flex-direction: column; align-items: center; gap: 2px; color: var(--ink-faint); font-size: 0.6rem; cursor: pointer; }
.swatch input { width: 26px; height: 20px; padding: 0; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: none; cursor: pointer; }
</style>
