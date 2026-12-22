<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from "vue"
import { useBridge } from "../../bridge/use.ts"
import type { FloraSite } from "../../bridge"
import { Button, Notice, Panel, Segmented, Tabs } from "../../kit/index.ts"
import { FLORA_PLACES, LIMITS } from "../../wiki/flora.ts"
import { sceneRect } from "../../wiki/sceneRect.ts"
import Favourites from "../common/Favourites.vue"
import GameSpecies from "./GameSpecies.vue"
import GenePanel from "./GenePanel.vue"
import Thumbs from "../common/Thumbs.vue"
import { Floragen } from "./floragen.ts"

/**
 * The floragen lab (planning/sprint-173-floragen-lab.md): a plant drawn as the game draws it, between its genes
 * and the favourites; under it its neighbours (click one to step there) and its spread over a few places, three
 * individuals each. The engine draws every plant under the page, in the boxes this lays out.
 */
const bridge = useBridge()
const lab = Floragen({ bridge: bridge })
const s = computed(() => lab.state.value)
const main = ref<HTMLElement | null>(null)
const near = ref<InstanceType<typeof Thumbs> | null>(null)
const spread = ref<InstanceType<typeof Thumbs> | null>(null)
const root = ref<HTMLElement | null>(null)
const fail = (error: unknown) => { lab.problem.value = error instanceof Error ? error.message : String(error) }

const looks = [
  { value: "game" as const, label: "As in game" },
  { value: "fine" as const, label: "Finest" },
  { value: "block1" as const, label: "1 m" },
  { value: "block2" as const, label: "½ m" },
  { value: "block4" as const, label: "¼ m" },
]
const look = computed({ get: () => s.value?.look ?? null, set: (v) => { if (v) lab.move("floragen.look", { look: v }) } })
const sizes = computed(() => (s.value?.sizes ?? []).map((z) => ({ value: z.id, label: z.id })))
const size = computed({ get: () => s.value?.size ?? null, set: (v) => { if (v) lab.move("floragen.size", { size: v }) } })
const sizeLabel = computed(() => s.value?.sizes.find((z) => z.id === s.value?.size)?.label ?? "")
// the right side: the game's species (what the mod grows, sprint 178), or the favourites (what's being found)
const shelf = ref<"game" | "favourites">("game")
const shelves = computed(() => [
    { id: "game" as const, label: `In game ${lab.species.value?.length ?? ""}`.trim() },
    { id: "favourites" as const, label: "Favourites" },
])
const stride = ref(0.25)
watch(() => s.value?.stride, (v) => { if (v !== undefined) stride.value = v })

// the last neighbour taken: what it moved is marked on the genes
const moved = ref<string[]>([])
const labelOf = (id: string) => id === "colours" ? "colours" : s.value?.genes.find((g) => g.id === id)?.label.toLowerCase() ?? id
const nearCells = computed(() => (s.value?.neighbours ?? []).map((ids) => ({ caption: ids.map(labelOf).join(", ") || "the same" })))
function take(i: number) {
    moved.value = s.value?.neighbours[i] ?? []
    lab.move("floragen.take", { index: i })
}

// the spread: a few places, three individuals each
const PER = 3
const places = ref<string[]>(["temperate", "taiga", "jungle", "mediterranean", "floor"])
const placesShown = computed(() => places.value.map((id) => FLORA_PLACES.find((p) => p.id === id)!).filter(Boolean))
const spreadCells = computed(() => placesShown.value.flatMap((p, i) => Array.from({ length: PER }, (_, k) => {
    const at = s.value?.spread[i * PER + k]
    return { caption: k === 0 ? p.title : "", title: p.title, dead: at && !at.lives ? `no: ${LIMITS[at.why] ?? at.why}` : null }
})))
function togglePlace(id: string) {
    places.value = places.value.includes(id) ? places.value.filter((p) => p !== id) : [...places.value, id].slice(-6)
}
watch(places, () => {
    const sites: FloraSite[] = placesShown.value.map((p) => ({ ...p.site }))
    lab.move("floragen.spread", { sites: sites }).then(() => nextTick(place))
}, { immediate: true })
function goTo(i: number) {
    const p = placesShown.value[Math.floor(i / PER)]
    if (p) lab.move("floragen.site", { site: { ...p.site } })
}

// where the engine draws each view: sent whenever anything moves
function place() {
    const rects = (els: (HTMLElement | null)[] | undefined, n: number) => Array.from({ length: n }, (_, i) => sceneRect(els?.[i] ?? null))
    bridge.send("floragen.place", {
        main: sceneRect(main.value),
        near: rects(near.value?.els, nearCells.value.length),
        spread: rects(spread.value?.els, spreadCells.value.length),
    }).catch(fail)
}
const sizesObserver = new ResizeObserver(() => place())
onMounted(() => {
    if (root.value) sizesObserver.observe(root.value)
    if (main.value) sizesObserver.observe(main.value)
    window.addEventListener("resize", place)
    nextTick(place)
})
onBeforeUnmount(() => {
    sizesObserver.disconnect()
    window.removeEventListener("resize", place)
})
watch(() => [nearCells.value.length, spreadCells.value.length], () => nextTick(place))
</script>

<template>
    <div ref="root" class="lab">
        <Panel class="side" title="floragen">
            <GenePanel :lab="lab" :moved="moved" />
        </Panel>
        <div class="centre">
            <div class="bar">
                <span v-if="s" class="name">{{ s.name }} <small>{{ s.preset }}</small></span>
                <span v-if="s?.editing" class="editing">» {{ s.editing.name }}{{ s.editing.changed ? " · changed" : "" }}</span>
                <span v-if="s && !s.lives" class="dead">can't live here: {{ LIMITS[s.why] ?? s.why }}</span>
                <span v-if="lab.drawn.value?.huge" class="dead">too big to draw: {{ lab.drawn.value.leaves }} leaves past the lab's budget even in whole blocks</span>
                <span v-else-if="lab.drawn.value" class="facts">{{ lab.drawn.value.quads.toLocaleString() }} quads · {{ lab.drawn.value.leaves.toLocaleString() }} leaves · leaves at {{ lab.drawn.value.grain === 1 ? "whole blocks" : `1/${lab.drawn.value.grain}` }}</span>
                <span class="spacer" />
                <Segmented v-model="look" :options="looks" size="sm" />
                <Segmented v-model="size" :options="sizes" size="sm" :title="sizeLabel" />
            </div>
            <div ref="main" class="main" />
            <Notice v-if="lab.problem.value" tone="danger" class="problem">{{ lab.problem.value }}</Notice>
            <div class="strip-head">
                <span class="title">Neighbours</span>
                <label class="stride">stride {{ Math.round(stride * 100) }}%
                    <input v-model.number="stride" type="range" min="0.05" max="1" step="0.05" @change="lab.move('floragen.stride', { share: stride })">
                </label>
                <Button size="sm" @click="lab.move('floragen.shuffle', {})">Shuffle</Button>
            </div>
            <div class="strip near"><Thumbs ref="near" :cells="nearCells" :columns="8" @pick="take" /></div>
            <div class="strip-head">
                <span class="title">Spread</span>
                <button v-for="p in FLORA_PLACES" :key="p.id" type="button" class="chip" :class="{ on: places.includes(p.id) }" @click="togglePlace(p.id)">{{ p.title }}</button>
            </div>
            <div class="strip spread"><Thumbs ref="spread" :cells="spreadCells" :columns="Math.max(1, spreadCells.length)" @pick="goTo" /></div>
        </div>
        <Panel class="side">
            <Tabs v-model="shelf" :tabs="shelves" class="shelves" />
            <GameSpecies v-if="shelf === 'game'" :lab="lab" />
            <Favourites v-else :lab="lab" :about="(a) => ({ title: `· ${a.name}`, small: `${a.preset} · ${a.size}`, game: a.game })" placeholder="hazel? berries, hedges"
                empty="None yet: ★ keeps the plant on the bench." @open="(id) => lab.move('floragen.open', { id: id })" />
        </Panel>
    </div>
</template>

<style scoped>
.lab { position: fixed; inset: 0; display: grid; grid-template-columns: 360px minmax(0, 1fr) 320px; gap: 12px; padding: 12px; pointer-events: none; }
.lab > .side { pointer-events: auto; min-width: 0; min-height: 0; }
.centre { display: flex; flex-direction: column; gap: 6px; min-width: 0; min-height: 0; }
.centre > :not(.main) { pointer-events: auto; }
.bar { display: flex; align-items: center; gap: 8px; padding: 6px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); }
.name { font-size: 0.85rem; white-space: nowrap; }
.name small, .title { color: var(--ink-faint); font: 0.66rem var(--font-display); text-transform: uppercase; }
.editing { color: var(--accent-hi); font-size: 0.75rem; white-space: nowrap; }
.shelves { margin-bottom: 10px; }
.dead { color: var(--danger); font-size: 0.75rem; white-space: nowrap; }
.spacer { flex: 1; }
.facts { color: var(--ink-faint); font-size: 0.7rem; white-space: nowrap; }
.main { flex: 1; min-height: 0; }
.problem { position: absolute; top: 70px; left: 50%; transform: translateX(-50%); }
.strip-head { display: flex; align-items: center; gap: 6px; flex-wrap: wrap; padding: 3px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); }
.strip { min-height: 0; }
.near { height: 150px; }
.spread { height: 120px; }
.stride { display: flex; align-items: center; gap: 6px; margin-left: auto; color: var(--ink-dim); font-size: 0.7rem; white-space: nowrap; }
.chip { padding: 2px 6px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: none; color: var(--ink-faint); font-size: 0.66rem; white-space: nowrap; cursor: pointer; }
.chip.on { border-color: var(--accent-hi); color: var(--ink); }
</style>
