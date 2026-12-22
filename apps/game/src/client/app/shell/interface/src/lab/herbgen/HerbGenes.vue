<script setup lang="ts">
import { computed } from "vue"
import type { Herb, HerbGene } from "../../bridge"
import { Dropdown, Field, Section, Slider } from "../../kit/index.ts"

/**
 * A herb's genes, each as its kind is edited: a slider for a number, a list for a choice, a hex for a colour. The
 * groups are what a herb is made of, in the order the painter reads them.
 */
const props = defineProps<{ genes: HerbGene[] }>()
const herb = defineModel<Herb>({ required: true })

const GROUPS: { title: string; ids: string[] }[] = [
    { title: "how it grows", ids: ["habit", "width", "height", "variant"] },
    { title: "leaves and stems", ids: ["leaf", "leaves", "leafSize", "spread", "droop", "green", "dry", "stem"] },
    { title: "flowers", ids: ["bloom", "petal", "eye", "bloomSize", "blooms"] },
    { title: "ears", ids: ["ear", "grain"] },
    { title: "fruit", ids: ["fruit", "fruitColour", "fruitSize", "fruits"] },
    { title: "roots", ids: ["root", "rootColour"] },
    { title: "mushroom", ids: ["cap", "capColour", "spots"] },
]
const byId = computed(() => new Map(props.genes.map((g) => [g.id, g])))
const groups = computed(() => GROUPS.map((g) => ({ title: g.title, genes: g.ids.map((id) => byId.value.get(id)).filter((x): x is HerbGene => !!x) })))
const options = (g: HerbGene) => g.choices.map((c) => ({ value: c, label: c }))
const get = (id: string) => herb.value[id]
function set(id: string, value: unknown) {
    herb.value = { ...herb.value, [id]: value }
}
</script>

<template>
    <div class="genes">
        <Section v-for="g in groups" :key="g.title" :title="g.title">
            <div class="grid">
                <template v-for="gene in g.genes" :key="gene.id">
                    <Slider v-if="gene.kind === 'number' || gene.kind === 'whole'" :model-value="Number(get(gene.id))" :label="gene.label"
                        :min="gene.lo" :max="gene.hi" :step="gene.kind === 'whole' ? 1 : 0.01"
                        :format="(v: number) => gene.kind === 'whole' ? String(v) : v.toFixed(2)"
                        @update:model-value="(v: number) => set(gene.id, v)" />
                    <Dropdown v-else-if="gene.kind === 'choice'" :model-value="String(get(gene.id))" :label="gene.label" :options="options(gene)"
                        @update:model-value="(v: string) => set(gene.id, v)" />
                    <label v-else class="colour">
                        <span class="swatch" :style="{ background: String(get(gene.id)) }" />
                        <span class="label">{{ gene.label }}</span>
                        <Field :model-value="String(get(gene.id))" mono
                            @update:model-value="(v: string) => set(gene.id, v.toLowerCase())" />
                    </label>
                </template>
            </div>
        </Section>
    </div>
</template>

<style scoped>
.genes { display: flex; flex-direction: column; gap: 8px; min-width: 0; }
.grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 6px 10px; }
.colour { display: grid; grid-template-columns: 14px minmax(0, 1fr); grid-template-rows: auto auto; gap: 2px 6px; align-items: center; min-width: 0; }
.colour :deep(.field) { grid-column: 1 / -1; min-width: 0; }
.swatch { width: 14px; height: 14px; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
.label { color: var(--ink-dim); font-size: 0.7rem; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
</style>
