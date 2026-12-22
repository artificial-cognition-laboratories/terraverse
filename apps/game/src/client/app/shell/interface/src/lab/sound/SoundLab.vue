<script setup lang="ts">
import { computed, onBeforeUnmount, ref, watch } from "vue"
import { useBridge } from "../../bridge/use.ts"
import type { SoundLibraryEntry, SoundPace, SoundSet } from "../../bridge"
import { Button, CodeArea, ListGroup, ListItem, Notice, Panel, Readout, SearchBox, Segmented, Slider, Tabs } from "../../kit/index.ts"
import { Sound } from "./sound.ts"

/**
 * The sound lab (planning/sprint-189-sound-lab.md): any sound heard as the game plays it, through the engine's own
 * voices and reverb. The store's sets and the candidates on the left; the open set's grains, tuning and pace in
 * the middle, with where it's heard from; the bed (wind and leaves) on the right.
 */
const bridge = useBridge()
const lab = Sound({ bridge: bridge })
const s = computed(() => lab.state.value)

type Shelf = "store" | "library" | "candidates"
const shelf = ref<Shelf>("store")
const shelves: { id: Shelf; label: string }[] = [{ id: "store", label: "Store" }, { id: "library", label: "Library" }, { id: "candidates", label: "Candidates" }]
const search = ref("")
// the library and candidates fill from outside (bun sound:library, a sweep): looked at again on opening their shelf
watch(shelf, () => { lab.move("sound.state", {}) })
const matches = (text: string) => text.toLowerCase().includes(search.value.trim().toLowerCase())

const keyOf = (set: SoundSet) => `${set.event}/${set.name}`
const open = ref<string | null>(null)
const events = computed(() => {
    const by = new Map<string, SoundSet[]>()
    for (const set of s.value?.sets ?? []) if (matches(keyOf(set))) by.set(set.event, [...(by.get(set.event) ?? []), set])
    return [...by.entries()]
})
const opened = computed(() => s.value?.sets.find((set) => keyOf(set) === open.value) ?? null)
const library = computed(() => {
    const by = new Map<string, SoundLibraryEntry[]>()
    for (const e of s.value?.library ?? [])
        if (matches(`${e.source} ${e.pack} ${e.name} ${e.tags.join(" ")}`)) by.set(`${e.source}/${e.pack}`, [...(by.get(`${e.source}/${e.pack}`) ?? []), e])
    return [...by.entries()]
})
const credit = (e: SoundLibraryEntry) => [e.licence, e.author && `by ${e.author}`, e.url].filter(Boolean).join(" · ")
const candidates = computed(() => (s.value?.candidates ?? []).filter((c) => matches(`${c.set} ${c.name}`)))

// the open set's tuning: as the engine has it, till it's dragged; sent on release
const gain = ref(0)
const pitch = ref(1)
watch(opened, (set) => { if (set) { gain.value = set.gain; pitch.value = set.pitch } }, { immediate: true })
const tune = () => { if (open.value) lab.move("sound.tune", { set: open.value, gain: gain.value, pitch: pitch.value }) }

const paces: { value: SoundPace; label: string }[] = [
    { value: "still", label: "Once" }, { value: "sneak", label: "Sneak" }, { value: "walk", label: "Walk" }, { value: "run", label: "Run" },
]
const pace = computed({
    get: () => (s.value?.walking === open.value ? s.value?.pace : null) ?? null,
    set: (p: SoundPace | null) => { if (p && open.value) lab.move("sound.walk", { set: open.value, pace: p }) },
})
const stop = () => { if (s.value?.walking) lab.move("sound.walk", { set: s.value.walking, pace: "still" }) }

// where it's heard: the place, and the source's distance and way
const distance = ref(2)
const angle = ref(0)
watch(s, (now) => { if (now) { distance.value = now.distance; angle.value = Math.round((now.angle * 180) / Math.PI) } }, { immediate: true })
const places = computed(() => (s.value?.places ?? []).map((p) => ({ value: p.name, label: p.name })))
const where = (place?: string) => {
    if (!s.value) return
    lab.move("sound.where", { place: place ?? s.value.place, distance: distance.value, angle: (angle.value * Math.PI) / 180 })
}
const place = computed({ get: () => s.value?.place ?? null, set: (p: string | null) => { if (p) where(p) } })
const about = computed(() => s.value?.places.find((p) => p.name === s.value?.place)?.about ?? "")

// the bed's scene, by slider
const wind = ref(0), from = ref(0), leaves = ref(0), openSky = ref(1)
watch(s, (now) => {
    if (!now) return
    wind.value = now.bed.wind
    from.value = Math.round((now.bed.from * 180) / Math.PI)
    leaves.value = now.bed.leaves
    openSky.value = now.bed.open
}, { immediate: true })
const bed = () => lab.move("sound.bed", { wind: wind.value, from: (from.value * Math.PI) / 180, leaves: leaves.value, open: openSky.value })

// beds.json as it's written: the engine's, till it's edited; sent a moment after the typing stops
const draft = ref("")
const wrong = ref(false)
watch(() => s.value?.bedText, (text) => { if (text !== undefined) { draft.value = text; wrong.value = false } }, { immediate: true })
let typing: ReturnType<typeof setTimeout> | undefined
watch(draft, (text) => {
    if (text === s.value?.bedText) return
    clearTimeout(typing)
    typing = setTimeout(async () => { wrong.value = !(await lab.move("sound.bedEdit", { text: text })) }, 400)
})
onBeforeUnmount(() => clearTimeout(typing))

const db = (v: number) => (v <= -119 ? "—" : `${v.toFixed(1)} dB`)
const heard = computed(() => {
    const h = lab.heard.value
    if (!h) return []
    return [{ label: "bed", value: db(h.total), lit: true }, { label: "wind", value: db(h.wind) }, { label: "leaves", value: db(h.leaves) }]
})
const way = (deg: number) => (deg === 0 ? "ahead" : `${Math.abs(deg)}° ${deg > 0 ? "left" : "right"}`)
const matter = (set: SoundSet) => {
    const m = set.matter
    if (!m) return "struck on nothing: a call"
    return [m.hold, m.grain && `${m.grain} mm`, m.density && `${m.density} kg/m³`, m.hardness && `Mohs ${m.hardness}`].filter(Boolean).join(" · ")
}
</script>

<template>
    <div class="lab">
        <Panel class="side" title="sounds">
            <Tabs v-model="shelf" :tabs="shelves" />
            <SearchBox v-model="search" label="Find" placeholder="step, grass…" />
            <div v-if="shelf === 'store'" class="list">
                <ListGroup v-for="[event, sets] in events" :key="event" :title="event">
                    <ListItem v-for="set in sets" :key="keyOf(set)" :on="keyOf(set) === open" @click="open = keyOf(set)">
                        {{ set.name }} <small class="count">{{ set.grains.length }}</small>
                    </ListItem>
                </ListGroup>
            </div>
            <div v-else-if="shelf === 'library'" class="list">
                <p v-if="!library.length" class="faint">Empty: bun sound:library import a pack, or freesound "a search".</p>
                <ListGroup v-for="[pack, sounds] in library" :key="pack" :title="pack">
                    <ListItem v-for="e in sounds" :key="e.file" :title="credit(e)" @click="lab.move('sound.play', { file: e.file, stored: false })">
                        {{ e.name }} <small class="count">{{ e.seconds.toFixed(1) }} s</small>
                    </ListItem>
                </ListGroup>
            </div>
            <div v-else class="list">
                <p v-if="!candidates.length" class="faint">None: a sweep's grains not kept land in .output/sound/candidates.</p>
                <ListItem v-for="c in candidates" :key="c.path" @click="lab.move('sound.play', { file: c.path, stored: false })">
                    {{ c.set }} <small class="count">{{ c.name }}</small>
                </ListItem>
            </div>
            <small class="path">{{ s?.store }}</small>
        </Panel>

        <div class="centre">
            <Panel title="where it's heard">
                <Segmented v-model="place" :options="places" size="sm" />
                <small class="faint">{{ about }}</small>
                <div class="pair">
                    <Slider v-model="distance" label="distance" :min="0.5" :max="60" :step="0.5" :format="(v) => `${v} m`" @change="where()" />
                    <Slider v-model="angle" label="way" :min="-180" :max="180" :step="15" :format="way" @change="where()" />
                </div>
            </Panel>
            <Panel v-if="opened" :title="`» ${keyOf(opened)}`" class="open">
                <small class="faint">{{ matter(opened) }} · struck at {{ opened.force }}</small>
                <div class="pair">
                    <Slider v-model="gain" label="gain" :min="-24" :max="12" :step="0.5" :format="(v) => `${v > 0 ? '+' : ''}${v} dB`" @change="tune" />
                    <Slider v-model="pitch" label="pitch" :min="0.5" :max="2" :step="0.01" :format="(v) => `×${v.toFixed(2)}`" @change="tune" />
                </div>
                <div class="row">
                    <span class="faint">fired as the game fires it</span>
                    <Segmented v-model="pace" :options="paces" size="sm" />
                    <Button size="sm" :disabled="!s?.walking" @click="stop">Stop</Button>
                </div>
                <div class="grains">
                    <ListItem v-for="g in opened.grains" :key="g.file" @click="lab.move('sound.play', { file: g.file, stored: true })">
                        <span class="file">{{ g.file.split("/").pop() }}</span>
                        <small class="count">{{ g.seconds.toFixed(2) }} s · {{ g.peak.toFixed(1) }} dB</small>
                        <small v-if="g.prompt" class="prompt" :title="g.prompt">{{ g.prompt }}</small>
                    </ListItem>
                </div>
            </Panel>
            <Panel v-else title="a set">
                <p class="faint">Open a set to hear its grains, fire it at a pace, and tune it.</p>
            </Panel>
            <Notice v-if="lab.problem.value" tone="danger">{{ lab.problem.value }}</Notice>
            <div class="bar">
                <span class="played">{{ lab.heard.value?.played || "nothing played yet" }}</span>
                <Button size="sm" :disabled="!s?.changed" @click="lab.move('sound.save', {})">Save{{ s?.changed ? " ·" : "" }}</Button>
            </div>
        </div>

        <Panel class="side bed" title="the bed">
            <Readout :items="heard" />
            <Slider v-model="wind" label="wind" :min="0" :max="30" :step="0.5" :format="(v) => `${v} m/s`" @change="bed" />
            <Slider v-model="from" label="from" :min="-180" :max="180" :step="15" :format="way" @change="bed" />
            <Slider v-model="leaves" label="leaves around" :min="0" :max="1" :step="0.05" :format="(v) => v.toFixed(2)" @change="bed" />
            <Slider v-model="openSky" label="open sky" :min="0" :max="1" :step="0.05" :format="(v) => v.toFixed(2)" @change="bed" />
            <CodeArea v-model="draft" :wrong="wrong" class="def" />
        </Panel>
    </div>
</template>

<style scoped>
.lab { position: fixed; inset: 0; display: grid; grid-template-columns: 280px minmax(0, 1fr) 380px; gap: 12px; padding: 12px; }
.side, .centre { min-width: 0; min-height: 0; }
.side { display: flex; flex-direction: column; gap: 10px; }
.side :deep(.body), .open :deep(.body) { display: flex; flex-direction: column; gap: 10px; flex: 1; min-height: 0; }
.list, .grains { display: flex; flex-direction: column; gap: 2px; overflow-y: auto; min-height: 0; flex: 1; }
.centre { display: flex; flex-direction: column; gap: 12px; }
.open { flex: 1; min-height: 0; display: flex; flex-direction: column; }
.pair { display: grid; grid-template-columns: minmax(0, 1fr) minmax(0, 1fr); gap: 16px; }
.row, .bar { display: flex; align-items: center; gap: 12px; min-width: 0; }
.bar { padding: 6px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); }
.played { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-size: 0.75rem; color: var(--accent-hi); }
.count { color: var(--ink-faint); margin-left: 6px; white-space: nowrap; }
.file { white-space: nowrap; }
.prompt { display: block; color: var(--ink-faint); font-size: 0.62rem; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.faint { color: var(--ink-faint); font-size: 0.7rem; margin: 0; }
.path { color: var(--ink-faint); font-size: 0.62rem; word-break: break-all; }
.def { flex: 1; min-height: 0; }
</style>
