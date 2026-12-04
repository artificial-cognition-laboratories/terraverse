<script setup lang="ts">
import { computed, ref, watch } from "vue"
import { Tabs } from "../../kit/index.ts"
import { body as bodyOf, STAR } from "../../system/model.ts"
import type { WorldDraftHandle } from "./draft.ts"
import Inspector from "./Inspector.vue"
import LineupPage from "./LineupPage.vue"
import StarsPage from "./StarsPage.vue"
import WorldTab from "./WorldTab.vue"

/** The system in depth: the star, the lineup, and whichever body the strip has chosen. */
const props = defineProps<{ draft: WorldDraftHandle }>()
const emit = defineEmits<{ reset: [] }>()

type Part = "star" | "system" | "body" | "land"
const PARTS = [
    { id: "star", label: "Star" },
    { id: "system", label: "System" },
    { id: "body", label: "Body" },
    { id: "land", label: "Land" },
] as const satisfies readonly { id: Part; label: string }[]

const selected = computed(() => props.draft.system.selected)
const chosen = computed(() => selected.value === STAR ? null : bodyOf(props.draft.system, selected.value))
const startBody = () => props.draft.system.bodies.find((b) => b.playable)!.id
const part = ref<Part>(selected.value === STAR ? "star" : "body")

// the strip and the tabs agree: the star has its own page, a body has the rest
watch(selected, (id) => {
    if (id === STAR) part.value = "star"
    else if (part.value === "star") part.value = "body"
})
watch(part, (next) => {
    if (next === "star") props.draft.system.selected = STAR
    else if ((next === "body" || next === "land") && selected.value === STAR) props.draft.system.selected = startBody()
})
</script>

<template>
    <div class="world-page">
        <div class="head">
            <span class="name">{{ chosen ? chosen.name : "The star" }}</span>
            <span v-if="chosen?.playable" class="start">you start here</span>
            <span class="hint">pick another in the strip above the planet</span>
        </div>
        <Tabs v-model="part" :tabs="PARTS" />
        <StarsPage v-if="part === 'star'" :draft="draft" />
        <LineupPage v-else-if="part === 'system'" :draft="draft" @reset="emit('reset')" />
        <Inspector v-else-if="part === 'body'" :draft="draft" />
        <WorldTab v-else :draft="draft" />
    </div>
</template>

<style scoped>
.world-page { display: flex; flex-direction: column; gap: 18px; min-width: 0; }
.head { display: flex; flex-wrap: wrap; align-items: baseline; gap: 4px 10px; padding-bottom: 10px; border-bottom: 1px solid var(--stone-4); }
.name { font: 18px var(--font-display); text-transform: uppercase; }
.start { color: var(--accent-hi); font: 10px var(--font-display); text-transform: uppercase; }
.hint { flex-basis: 100%; color: var(--ink-dim); font-size: 11px; }
</style>
