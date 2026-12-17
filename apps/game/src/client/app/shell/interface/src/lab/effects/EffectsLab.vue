<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from "vue"
import { useBridge } from "../../bridge/use.ts"
import type { EffectsMotion, EffectsScene } from "../../bridge"
import { Button, CodeArea, Field, ListItem, Notice, Panel, Readout, Segmented } from "../../kit/index.ts"
import { sceneRect } from "../../wiki/sceneRect.ts"
import { Effects } from "./effects.ts"

/**
 * The effects lab (planning/sprint-183-effects.md): an effect made of voxels, edited as its definition and
 * played on the stage as it changes. The engine plays and draws it under the page, in the box this leaves; a
 * click on the floor plays it there.
 */
const bridge = useBridge()
const lab = Effects({ bridge: bridge })
const s = computed(() => lab.state.value)

// the definition being written: the engine's, till it's edited; sent a moment after the typing stops
const draft = ref("")
const wrong = ref(false)
watch(() => s.value?.text, (text) => { if (text !== undefined) { draft.value = text; wrong.value = false } }, { immediate: true })
let typing: ReturnType<typeof setTimeout> | undefined
watch(draft, (text) => {
    if (text === s.value?.text) return
    clearTimeout(typing)
    typing = setTimeout(async () => { wrong.value = !(await lab.move("effects.edit", { text: text })) }, 400)
})

const motions: { value: EffectsMotion; label: string }[] = [
    { value: "still", label: "Still" }, { value: "circle", label: "Circling" }, { value: "throw", label: "Thrown" },
]
const scenes: { value: EffectsScene; label: string }[] = [{ value: "night", label: "Night" }, { value: "day", label: "Day" }]
const copyChoices = [1, 10, 50, 200].map((n) => ({ value: n, label: `×${n}` }))
const how = (change: { motion?: EffectsMotion; repeat?: boolean; copies?: number }) => {
    if (!s.value) return
    lab.move("effects.how", { motion: change.motion ?? s.value.motion, repeat: change.repeat ?? s.value.repeat, copies: change.copies ?? s.value.copies })
}
const motion = computed({ get: () => s.value?.motion ?? null, set: (v: EffectsMotion | null) => { if (v) how({ motion: v }) } })
const copies = computed({ get: () => s.value?.copies ?? null, set: (v: number | null) => { if (v) how({ copies: v }) } })
const scene = computed({ get: () => s.value?.scene ?? null, set: (v: EffectsScene | null) => { if (v) lab.move("effects.scene", { scene: v }) } })

const newName = ref("")
async function add() {
    if (await lab.move("effects.add", { name: newName.value.trim() })) newName.value = ""
}

const readout = computed(() => {
    const t = lab.stats.value
    if (!t) return []
    return [
        { label: "voxels", value: t.voxels.toLocaleString(), lit: true },
        { label: "glow · solid", value: `${t.glow.toLocaleString()} · ${t.solid.toLocaleString()}` },
        { label: "playing", value: String(t.playing) },
        { label: "step", value: `${t.stepMs.toFixed(2)} ms` },
        { label: "draw (cpu)", value: `${t.drawMs.toFixed(2)} ms` },
        { label: "fps", value: t.fps.toFixed(0) },
        ...(t.dropped > 0 ? [{ label: "dropped", value: t.dropped.toLocaleString() }] : []),
    ]
})

// where the engine draws the stage: sent whenever anything moves
const stage = ref<HTMLElement | null>(null)
const root = ref<HTMLElement | null>(null)
const place = () => { bridge.send("effects.place", { rect: sceneRect(stage.value) }).catch(() => {}) }
const sizes = new ResizeObserver(() => place())
onMounted(() => {
    if (root.value) sizes.observe(root.value)
    if (stage.value) sizes.observe(stage.value)
    window.addEventListener("resize", place)
    nextTick(place)
})
onBeforeUnmount(() => {
    sizes.disconnect()
    window.removeEventListener("resize", place)
    clearTimeout(typing)
})
</script>

<template>
    <div ref="root" class="lab">
        <Panel class="side" title="effects">
            <div class="list">
                <ListItem v-for="name in s?.effects ?? []" :key="name" :on="name === s?.open" @click="lab.move('effects.open', { name: name })">
                    {{ name }}
                </ListItem>
            </div>
            <div class="add">
                <Field v-model="newName" placeholder="a new one, from this" />
                <Button size="sm" :disabled="!newName.trim()" @click="add">Add</Button>
            </div>
            <div class="file">
                <Button size="sm" :disabled="!s?.changed" @click="lab.move('effects.save', {})">Save{{ s?.changed ? " ·" : "" }}</Button>
                <Button size="sm" :disabled="(s?.effects.length ?? 0) < 2" @click="lab.move('effects.remove', {})">Remove</Button>
            </div>
            <small class="path">{{ s?.file }}</small>
        </Panel>
        <div class="centre">
            <div class="bar">
                <span v-if="s" class="name">» {{ s.open }}</span>
                <Readout :items="readout" class="stats" />
            </div>
            <div ref="stage" class="stage" />
            <Notice v-if="lab.problem.value" tone="danger" class="problem">{{ lab.problem.value }}</Notice>
            <div class="how">
                <Button size="sm" @click="lab.move('effects.play', {})">Play</Button>
                <label class="repeat"><input type="checkbox" :checked="s?.repeat" @change="how({ repeat: ($event.target as HTMLInputElement).checked })"> repeat</label>
                <Segmented v-model="motion" :options="motions" size="sm" />
                <Segmented v-model="copies" :options="copyChoices" size="sm" />
                <Segmented v-model="scene" :options="scenes" size="sm" />
                <span class="hint">drag turns · wheel zooms · click the floor: it plays there</span>
            </div>
        </div>
        <Panel class="side editor" title="definition">
            <CodeArea v-model="draft" :wrong="wrong" />
        </Panel>
    </div>
</template>

<style scoped>
.lab { position: fixed; inset: 0; display: grid; grid-template-columns: 240px minmax(0, 1fr) 420px; gap: 12px; padding: 12px; pointer-events: none; }
.lab > .side { pointer-events: auto; min-width: 0; min-height: 0; display: flex; flex-direction: column; gap: 10px; }
.editor :deep(.code) { width: 100%; }
.editor :deep(.body) { display: flex; flex-direction: column; flex: 1; min-height: 0; }
.list { display: flex; flex-direction: column; gap: 2px; overflow-y: auto; min-height: 0; }
.add, .file { display: flex; gap: 6px; align-items: center; }
.add > :first-child { flex: 1; min-width: 0; }
.path { color: var(--ink-faint); font-size: 0.62rem; word-break: break-all; }
.centre { position: relative; display: flex; flex-direction: column; gap: 6px; min-width: 0; min-height: 0; }
.centre > :not(.stage) { pointer-events: auto; }
.bar, .how { display: flex; align-items: center; gap: 12px; padding: 6px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); min-width: 0; }
.how { flex-wrap: wrap; }
.name { font-size: 0.85rem; white-space: nowrap; color: var(--accent-hi); }
.stats { min-width: 0; overflow: hidden; }
.stage { flex: 1; min-height: 0; }
.problem { position: absolute; top: 52px; left: 50%; transform: translateX(-50%); max-width: 90%; }
.repeat { display: flex; align-items: center; gap: 4px; color: var(--ink-dim); font-size: 0.72rem; white-space: nowrap; }
.hint { color: var(--ink-faint); font-size: 0.7rem; white-space: nowrap; }
</style>
