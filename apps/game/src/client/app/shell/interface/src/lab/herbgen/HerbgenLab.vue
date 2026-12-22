<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from "vue"
import { useBridge } from "../../bridge/use.ts"
import type { HerbLayout } from "../../bridge"
import { Button, Field, ListGroup, ListItem, Notice, Panel, SearchBox, Segmented } from "../../kit/index.ts"
import { sceneRect } from "../../wiki/sceneRect.ts"
import HerbGenes from "./HerbGenes.vue"
import { Herbgen } from "./herbgen.ts"

/**
 * The herbgen lab (planning/sprint-193-herbs.md): the small plants of the quarter grid, each painted from its genes.
 * Every stage's sprite is shown here as the painter draws it, pixel for pixel; under the page the engine draws it as
 * the game does: one plant, a field of them, or a row of each stage. Save writes it into herbs.json and bakes the
 * game's crop table; a new id saves a new herb after the rest.
 */
const bridge = useBridge()
const lab = Herbgen({ bridge: bridge })
const s = computed(() => lab.state.value)
const meadow = ref<HTMLElement | null>(null)

const search = ref("")
const groups = computed(() => {
    const out = new Map<string, { id: string; name: string }[]>()
    const q = search.value.trim().toLowerCase()
    for (const h of s.value?.herbs ?? []) {
        if (q && !h.name.toLowerCase().includes(q) && !h.id.includes(q) && !h.habit.includes(q)) continue
        out.set(h.habit, [...(out.get(h.habit) ?? []), h])
    }
    return [...out.entries()]
})
const isNew = computed(() => !!lab.draft.value && !s.value?.herbs.some((h) => h.id === lab.draft.value?.id))

const ZOOMS = [2, 3, 4, 6].map((z) => ({ value: z, label: `×${z}` }))
const zoom = ref(4)
const LAYOUTS: { value: HerbLayout; label: string }[] = [{ value: "single", label: "One" }, { value: "field", label: "Field" }, { value: "rows", label: "Each stage" }]
const stages = computed(() => [{ value: -1, label: "last" }, ...(lab.painted.value?.stages ?? []).map((st, i) => ({ value: i, label: st.phase }))])

// where the engine draws the meadow: sent whenever the page moves
function place() {
    bridge.send("herbgen.place", { rect: sceneRect(meadow.value) }).catch(() => {})
}
let observer: ResizeObserver | undefined
onMounted(() => {
    observer = new ResizeObserver(() => place())
    if (meadow.value) observer.observe(meadow.value)
    window.addEventListener("resize", place)
    nextTick(place)
})
onBeforeUnmount(() => {
    observer?.disconnect()
    window.removeEventListener("resize", place)
    bridge.send("herbgen.place", { rect: null }).catch(() => {})
})
watch(() => lab.painted.value, () => nextTick(place))
</script>

<template>
    <div class="lab">
        <Panel class="side" title="herbs">
            <SearchBox v-model="search" label="find" placeholder="name or habit" />
            <div class="list">
                <ListGroup v-for="[habit, herbs] in groups" :key="habit" :title="habit">
                    <ListItem v-for="h in herbs" :key="h.id" :on="h.id === lab.draft.value?.id" @click="lab.open(h.id)">{{ h.name }}</ListItem>
                </ListGroup>
            </div>
            <small class="path">{{ s?.herbs.length ?? 0 }} herbs · {{ s?.file }}</small>
        </Panel>
        <div class="centre">
            <div v-if="lab.draft.value" class="bar">
                <span class="mark">»</span>
                <Field v-model="lab.draft.value.id" placeholder="id" mono />
                <Field v-model="lab.draft.value.name" placeholder="name" />
                <Button size="sm" @click="lab.another()">Another individual</Button>
                <Button size="sm" variant="primary" @click="lab.save()">{{ isNew ? "Save as new herb" : "Save to the game" }}</Button>
            </div>
            <Notice v-if="lab.problem.value" tone="danger">{{ lab.problem.value }}</Notice>
            <Notice v-else-if="lab.saved.value" tone="info">Saved {{ lab.saved.value }} and baked the crop table: stage the game (bun run stage) to see it there.</Notice>
            <div v-if="lab.painted.value" class="strip">
                <figure v-for="(st, i) in lab.painted.value.stages" :key="i" :class="{ on: lab.stage.value === i }" @click="lab.stage.value = i">
                    <img :src="st.url" :style="{ width: `${st.width * zoom}px`, height: `${st.height * zoom}px` }" alt="">
                    <figcaption>{{ st.phase }} · {{ st.quarters * 25 }} cm</figcaption>
                </figure>
                <figure class="icon">
                    <img :src="lab.painted.value.produce.url" :style="{ width: `${16 * zoom}px` }" alt="">
                    <figcaption>yields</figcaption>
                </figure>
                <figure class="icon">
                    <img :src="lab.painted.value.seed.url" :style="{ width: `${16 * zoom}px` }" alt="">
                    <figcaption>seed</figcaption>
                </figure>
            </div>
            <div class="controls">
                <Segmented v-model="lab.layout.value" :options="LAYOUTS" size="sm" />
                <Segmented v-model="lab.stage.value" :options="stages" size="sm" look="line" />
                <span class="grow" />
                <Segmented v-model="zoom" :options="ZOOMS" size="sm" look="line" />
            </div>
            <div ref="meadow" class="meadow" />
        </div>
        <Panel class="side" title="genes">
            <HerbGenes v-if="lab.draft.value && s" v-model="lab.draft.value" :genes="s.genes" />
            <pre v-if="lab.draft.value?.game" class="game">{{ JSON.stringify(lab.draft.value.game, null, 1) }}</pre>
        </Panel>
    </div>
</template>

<style scoped>
.lab { position: fixed; inset: 0; display: grid; grid-template-columns: 230px minmax(0, 1fr) 380px; gap: 12px; padding: 12px; }
.side { min-width: 0; min-height: 0; display: flex; flex-direction: column; gap: 10px; overflow-y: auto; }
.list { display: flex; flex-direction: column; gap: 6px; min-height: 0; }
.path { color: var(--ink-faint); font-size: 0.62rem; word-break: break-all; }
.centre { display: flex; flex-direction: column; gap: 10px; min-width: 0; min-height: 0; }
.bar { display: flex; align-items: center; gap: 8px; padding: 6px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); min-width: 0; }
.bar > :deep(.field) { min-width: 0; flex: 1; }
.mark { color: var(--accent-hi); }
.strip { display: flex; align-items: flex-end; gap: 14px; padding: 10px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass); overflow-x: auto; min-height: 0; flex: none; max-height: 45vh; }
figure { margin: 0; display: flex; flex-direction: column; align-items: center; gap: 4px; cursor: pointer; flex: none; }
figure img { image-rendering: pixelated; border-bottom: 2px solid #5a4030; }
figure.on img { outline: 1px solid var(--accent-hi); }
figure.icon { cursor: default; }
figure.icon img { border-bottom: 0; }
figcaption { color: var(--ink-dim); font-size: 0.66rem; white-space: nowrap; }
.controls { display: flex; align-items: center; gap: 8px; min-width: 0; flex-wrap: wrap; }
.grow { flex: 1; }
.meadow { flex: 1; min-height: 240px; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
.game { margin: 0; padding: 6px; color: var(--ink-faint); font-size: 0.62rem; white-space: pre-wrap; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
</style>
