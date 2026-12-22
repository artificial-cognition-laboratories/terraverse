<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from "vue"
import { useBridge } from "../../bridge/use.ts"
import type { FaunagenGroundId, FaunagenLookId } from "../../bridge/faunagen"
import { Button, Notice, Panel, Readout, Segmented, Tabs } from "../../kit/index.ts"
import { sceneRect } from "../../wiki/sceneRect.ts"
import Thumbs from "../common/Thumbs.vue"
import Favourites from "../common/Favourites.vue"
import GameCreatures from "./GameCreatures.vue"
import GenePanel from "./GenePanel.vue"
import { Faunagen } from "./faunagen.ts"

/**
 * The faunagen lab (planning/sprint-175-faunagen-lab.md): a creature moving as the game will move it, between its
 * genes and the favourites; under it its neighbours, moving at the same speed (as fast as each can) (click one to
 * step there). The engine walks and draws every creature under the page, in the boxes this lays out.
 */
const bridge = useBridge()
const lab = Faunagen({ bridge: bridge })
const s = computed(() => lab.state.value)
const strike = () => { bridge.send("faunagen.strike", {}).catch(fail) }
// the right side: the game's creatures (what the mod has, sprint 177), or the favourites (what's being found)
const shelf = ref<"game" | "favourites">("game")
const shelves = computed(() => [
    { id: "game" as const, label: `In game ${lab.species.value?.length ?? ""}`.trim() },
    { id: "favourites" as const, label: "Favourites" },
])
const main = ref<HTMLElement | null>(null)
const near = ref<InstanceType<typeof Thumbs> | null>(null)
const root = ref<HTMLElement | null>(null)
const fail = (error: unknown) => { lab.problem.value = error instanceof Error ? error.message : String(error) }

// how they're walked: the engine's say, a draft while a slider moves
const speed = ref(0.4)
const turn = ref(0)
watch(() => s.value?.walk, (w) => { if (w) { speed.value = w.speed; turn.value = w.turn } }, { immediate: true })
const grounds = computed(() => (s.value?.grounds ?? []).map((g) => ({ value: g.id, label: g.label })))
const ground = computed({
    get: () => s.value?.walk.ground ?? null,
    set: (v: FaunagenGroundId | null) => { if (v) walk({ ground: v }) },
})
function walk(change: { speed?: number; turn?: number; ground?: FaunagenGroundId }) {
    if (!s.value) return
    lab.move("faunagen.walk", { speed: change.speed ?? speed.value, turn: change.turn ?? turn.value, ground: change.ground ?? s.value.walk.ground })
}
const looks = computed(() => (s.value?.looks ?? []).map((l) => ({ value: l.id, label: l.label })))
const look = computed({
    get: () => s.value?.look ?? null,
    set: (v: FaunagenLookId | null) => { if (v) lab.move("faunagen.look", { look: v }) },
})
const stride = ref(0.25)
watch(() => s.value?.stride, (v) => { if (v !== undefined) stride.value = v })

// what it is and how it's going
const body = computed(() => s.value?.body ?? null)
const ofTop = computed(() => body.value ? Math.min(1, speed.value / body.value.top) : 0)
const facts = computed(() => !body.value ? [] : [
    { label: "height", value: `${body.value.height.toFixed(2)} m` },
    { label: "mass", value: body.value.mass >= 1000 ? `${(body.value.mass / 1000).toFixed(1)} t` : `${Math.round(body.value.mass)} kg` },
    { label: "top", value: `${body.value.top.toFixed(1)} m/s` },
    ...body.value.gaits.slice(1).map((g) => ({ label: `${g.id} from`, value: `${g.from.toFixed(1)} m/s` })),
])
const going = computed(() => {
    const f = lab.flying.value
    if (f) return [
        { label: "flight", value: f.flying, lit: true },
        { label: "speed", value: `${f.speed.toFixed(2)} m/s` },
        { label: "power", value: `${Math.round(f.power * 100)}%` },
        { label: "wingbeat", value: `${f.beat.toFixed(1)} /s` },
        { label: "bank", value: `${Math.round(f.bank * 57.3)}°` },
    ]
    const w = lab.walking.value
    if (!w) return []
    return [
        { label: "gait", value: w.gait, lit: true },
        { label: "speed", value: `${w.speed.toFixed(2)} m/s` },
        { label: "froude", value: w.froude.toFixed(2) },
        { label: "stride", value: `${w.stride.toFixed(2)} m` },
        { label: "cadence", value: `${w.cadence.toFixed(2)} /s` },
        { label: "feet down", value: (w.down.length === 2 ? ["L", "R"] : ["LF", "RF", "LH", "RH"]).map((f, i) => w.down[i] ? f : "··").join(" ") },
    ]
})

// the last neighbour taken: what it moved is marked on the genes
const moved = ref<string[]>([])
const labelOf = (id: string) => id === "coat" ? "coat" : s.value?.genes.find((g) => g.id === id)?.label.toLowerCase() ?? id
const nearCells = computed(() => (s.value?.neighbours ?? []).map((ids) => ({ caption: ids.map(labelOf).join(", ") || "the same" })))
function take(i: number) {
    moved.value = s.value?.neighbours[i] ?? []
    lab.move("faunagen.take", { index: i })
}

// where the engine draws each view: sent whenever anything moves
function place() {
    const rects = (els: (HTMLElement | null)[] | undefined, n: number) => Array.from({ length: n }, (_, i) => sceneRect(els?.[i] ?? null))
    bridge.send("faunagen.place", { main: sceneRect(main.value), near: rects(near.value?.els, nearCells.value.length) }).catch(fail)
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
watch(() => nearCells.value.length, () => nextTick(place))
</script>

<template>
    <div ref="root" class="lab">
        <Panel class="side" title="faunagen">
            <GenePanel :lab="lab" :moved="moved" />
        </Panel>
        <div class="centre">
            <div class="bar">
                <span v-if="s" class="name">{{ s.preset }} <small>{{ s.plan }}</small></span>
                <span v-if="s?.editing" class="editing">» {{ s.editing.name }}{{ s.editing.changed ? " · changed" : "" }}</span>
                <Readout :items="facts" class="facts" />
            </div>
            <div ref="main" class="main" />
            <Readout v-if="going.length" :items="going" class="going" />
            <Notice v-if="lab.problem.value" tone="danger" class="problem">{{ lab.problem.value }}</Notice>
            <div class="walk">
                <label class="control">speed {{ speed.toFixed(2) }} m/s · {{ Math.round(ofTop * 100) }}% of top
                    <input v-model.number="speed" type="range" min="0" :max="body ? Math.ceil(body.top) : 12" step="0.05" @change="walk({ speed: speed })">
                </label>
                <label class="control">turning {{ turn.toFixed(1) }} rad/s
                    <input v-model.number="turn" type="range" min="-1.5" max="1.5" step="0.1" @change="walk({ turn: turn })">
                </label>
                <Segmented v-model="ground" :options="grounds" size="sm" />
                <Segmented v-model="look" :options="looks" size="sm" />
                <Button v-if="body?.strikes" size="sm" @click="strike">Strike</Button>
                <Button v-if="body?.flies" size="sm" @click="lab.move('faunagen.fly', {})">{{ lab.flying.value ? "Land" : "Take off" }}</Button>
                <span class="hint">click the ground: it {{ lab.flying.value ? "lands" : "walks" }} there</span>
            </div>
            <div class="strip-head">
                <span class="title">Neighbours</span>
                <label class="stride">stride {{ Math.round(stride * 100) }}%
                    <input v-model.number="stride" type="range" min="0.05" max="1" step="0.05" @change="lab.move('faunagen.stride', { share: stride })">
                </label>
                <Button size="sm" @click="lab.move('faunagen.shuffle', {})">Shuffle</Button>
            </div>
            <div class="strip near"><Thumbs ref="near" :cells="nearCells" :columns="4" @pick="take" /></div>
            <div v-if="s" class="strip-head sounds">
                <span class="title">Sounds · {{ s.sounds.name }}</span>
                <span v-if="s.sounds.silent" class="hint">{{ s.sounds.silent }}</span>
                <template v-else>
                    <span v-for="set in s.sounds.sets" :key="set.event" class="set">
                        <span class="title">{{ set.event }}{{ set.set !== s.sounds.name ? ` · ${set.set}` : "" }}</span>
                        <span v-if="!set.grains.length" class="hint">none</span>
                        <Button v-for="(g, i) in set.grains" :key="g.file" size="sm" :title="`${g.seconds.toFixed(2)} s`"
                            @click="lab.move('faunagen.sound', { event: set.event, set: set.set, file: g.file })">{{ i + 1 }}</Button>
                    </span>
                </template>
            </div>
        </div>
        <Panel class="side">
            <Tabs v-model="shelf" :tabs="shelves" class="shelves" />
            <GameCreatures v-if="shelf === 'game'" :lab="lab" />
            <Favourites v-else :lab="lab" :about="(a) => ({ title: '', small: `${a.preset} · ${a.plan}`, game: a.game })" placeholder="grazer? long legs, flees"
                empty="None yet: ★ keeps the creature on the bench." @open="(id) => lab.move('faunagen.open', { id: id })" />
        </Panel>
    </div>
</template>

<style scoped>
.lab { position: fixed; inset: 0; display: grid; grid-template-columns: 340px minmax(0, 1fr) 300px; gap: 12px; padding: 12px; pointer-events: none; }
.lab > .side { pointer-events: auto; min-width: 0; min-height: 0; }
.centre { position: relative; display: flex; flex-direction: column; gap: 6px; min-width: 0; min-height: 0; }
.centre > :not(.main) { pointer-events: auto; }
.bar { display: flex; align-items: center; gap: 12px; padding: 6px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); min-width: 0; }
.name { font-size: 0.85rem; white-space: nowrap; }
.name small, .title { color: var(--ink-faint); font: 0.66rem var(--font-display); text-transform: uppercase; }
.facts { min-width: 0; overflow: hidden; }
.editing { color: var(--accent-hi); font-size: 0.75rem; white-space: nowrap; }
.shelves { margin-bottom: 10px; }
.main { flex: 1; min-height: 0; }
.going { position: absolute; top: 52px; left: 8px; pointer-events: none !important; }
.problem { position: absolute; top: 70px; left: 50%; transform: translateX(-50%); }
.hint { color: var(--ink-faint); font-size: 0.7rem; white-space: nowrap; }
.walk { display: flex; align-items: center; gap: 14px; flex-wrap: wrap; padding: 6px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); }
.control { display: flex; flex-direction: column; gap: 3px; min-width: 180px; color: var(--ink-dim); font-size: 0.7rem; white-space: nowrap; }
.strip-head { display: flex; align-items: center; gap: 6px; padding: 3px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); }
.strip { min-height: 0; }
.near { height: 260px; }
.sounds { flex-wrap: wrap; min-width: 0; row-gap: 4px; }
.set { display: flex; align-items: center; gap: 3px; margin-right: 10px; }
.stride { display: flex; align-items: center; gap: 6px; margin-left: auto; color: var(--ink-dim); font-size: 0.7rem; white-space: nowrap; }
</style>
