<script setup lang="ts">
import { computed } from "vue"
import { useBridge } from "../../bridge/use.ts"
import type { MaterialsStyle } from "../../bridge"
import { Button, Field, ListGroup, ListItem, Notice, Panel, Section, Slider } from "../../kit/index.ts"
import MaterialEditor from "./MaterialEditor.vue"
import TileView from "./TileView.vue"
import { Materials } from "./materials.ts"

/**
 * The materials lab (planning/sprint-192-materials.md): a material's look painted from what it's made of, by the
 * real painter (look::paint), as its minerals, grain, fabric and inclusions change; and the painter's style tuned
 * over every material at once.
 */
const lab = Materials({ bridge: useBridge() })
const s = computed(() => lab.state.value)
const rocks = computed(() => s.value?.entries.filter((e) => e.rock === e.id) ?? [])
const ores = computed(() => s.value?.entries.filter((e) => e.rock !== e.id) ?? [])

const STYLE: { key: keyof MaterialsStyle; label: string; max: number }[] = [
    { key: "grain_px", label: "1 mm grain (px)", max: 6 }, { key: "grain_power", label: "grain growth", max: 1 },
    { key: "inclusion_px", label: "1 mm inclusion (px)", max: 4 }, { key: "inclusion_power", label: "inclusion growth", max: 1 },
    { key: "relief", label: "relief", max: 2 }, { key: "sheen", label: "sheen", max: 2 },
    { key: "outline", label: "outline", max: 1 }, { key: "noise", label: "speckle", max: 0.3 },
    { key: "coverage", label: "seen coverage", max: 3 }, { key: "vein_scale", label: "vein width ×", max: 10 },
]
const styleChanged = computed(() => !!s.value && !!lab.style.value
    && STYLE.some(({ key }) => s.value!.style[key] !== lab.style.value![key]))
</script>

<template>
    <div class="lab">
        <Panel class="side" title="materials">
            <div class="list">
                <ListGroup v-if="(s?.candidates.length ?? 0) > 0" title="kept ★">
                    <ListItem v-for="c in s?.candidates" :key="c.id" :on="c.id === lab.draft.value?.id" @click="lab.open(c.id)">
                        {{ c.name || c.id }}
                    </ListItem>
                </ListGroup>
                <ListGroup title="ores and gems">
                    <ListItem v-for="e in ores" :key="e.id" :on="e.id === lab.draft.value?.id" @click="lab.open(e.id)">{{ e.name }}</ListItem>
                </ListGroup>
                <ListGroup title="rocks">
                    <ListItem v-for="e in rocks" :key="e.id" :on="e.id === lab.draft.value?.id" @click="lab.open(e.id)">{{ e.name }}</ListItem>
                </ListGroup>
            </div>
            <small class="path">{{ s?.file }}</small>
        </Panel>
        <div class="centre">
            <div v-if="lab.draft.value" class="bar">
                <span class="name">»</span>
                <Field v-model="lab.draft.value.id" placeholder="id" mono />
                <Field v-model="lab.draft.value.name" placeholder="name" />
                <Button size="sm" @click="lab.seed.value++">Another seed</Button>
                <Button size="sm" @click="lab.keep()">Keep ★</Button>
                <Button v-if="s?.candidates.some((c) => c.id === lab.draft.value?.id)" size="sm" variant="ghost"
                    @click="lab.unkeep(lab.draft.value.id)">Forget</Button>
                <Button size="sm" variant="primary" @click="lab.save()">Save to the game</Button>
            </div>
            <Notice v-if="lab.problem.value" tone="danger">{{ lab.problem.value }}</Notice>
            <TileView :small="lab.small.value" :large="lab.large.value" :wall="lab.wall.value" :cube="lab.cube.value" />
            <Section v-if="lab.style.value" title="the painter's style, for every material">
                <div class="style">
                    <Slider v-for="k in STYLE" :key="k.key" v-model="lab.style.value[k.key]" :label="k.label" :min="0" :max="k.max" :step="0.01" :format="(v: number) => v.toFixed(2)" />
                </div>
                <div class="row">
                    <Button size="sm" :disabled="!styleChanged" @click="lab.saveStyle()">Save style{{ styleChanged ? " ·" : "" }}</Button>
                    <Button size="sm" variant="ghost" :disabled="!styleChanged" @click="lab.resetStyle()">As saved</Button>
                </div>
            </Section>
        </div>
        <Panel class="side" title="made of">
            <MaterialEditor v-if="lab.draft.value && s" v-model="lab.draft.value" :minerals="s.minerals" :fabrics="s.fabrics" :habits="s.habits" />
        </Panel>
    </div>
</template>

<style scoped>
.lab { position: fixed; inset: 0; display: grid; grid-template-columns: 240px minmax(0, 1fr) 400px; gap: 12px; padding: 12px; }
.side { min-width: 0; min-height: 0; display: flex; flex-direction: column; gap: 10px; overflow-y: auto; }
.list { display: flex; flex-direction: column; gap: 6px; min-height: 0; }
.path { color: var(--ink-faint); font-size: 0.62rem; word-break: break-all; }
.centre { display: flex; flex-direction: column; gap: 10px; min-width: 0; min-height: 0; overflow-y: auto; }
.bar { display: flex; align-items: center; gap: 8px; padding: 6px 8px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass-strong); min-width: 0; }
.bar > :deep(.field) { min-width: 0; flex: 1; }
.name { color: var(--accent-hi); }
.style { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 6px 12px; }
.row { display: flex; gap: 6px; margin-top: 6px; }
</style>
