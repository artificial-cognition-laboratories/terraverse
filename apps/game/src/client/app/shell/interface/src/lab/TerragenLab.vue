<script setup lang="ts">
import { computed, ref, watch } from "vue"
import { useBridge } from "../bridge/use.ts"
import type { PlanetariumBody } from "../bridge/index.ts"
import { Button, Field, Notice, Panel, Progress } from "../kit/index.ts"
import { usePlanetarium } from "../planetarium/use.ts"
import LayerRail from "../worldgen/LayerRail.vue"
import type { OverlayId } from "../worldgen/fields.ts"
import Changes from "./Changes.vue"
import Look from "./Look.vue"
import Parts from "./Parts.vue"
import Profile from "./Profile.vue"
import Readout from "./Readout.vue"
import Views from "./Views.vue"
import Stages from "./Stages.vue"
import { Inspect } from "./inspect.ts"
import Pipeline from "./Pipeline.vue"
import { Lab } from "./lab.ts"

/**
 * The terragen lab (planning/sprint-172-terragen-lab.md): the planet a code makes with terragen's
 * knobs as tuned, between the knobs and what's changed. A change makes the planet again (the old one
 * stays till the new one's built), from the same camera.
 */
const bridge = useBridge()
const lab = Lab({ bridge: bridge })
const inspect = Inspect({ bridge: bridge })
// a 157 088-block world (size 2): a grid cell ~350 blocks, room below it for valleys and ridges (sprint 180)
const DEFAULT_CODE = "TF30.dGVycmE.AgKAqoCAAGZAgICAgICAgICCVQ"
const code = ref(DEFAULT_CODE)
const draft = ref(DEFAULT_CODE)
const layer = ref<OverlayId | string>("terrain")
// the land's parts turned off (Parts.vue): only in what's shown
const partsOff = ref<string[]>([])
const parts = computed(() => partsOff.value.length ? Object.fromEntries(partsOff.value.map((n) => [n, false])) : undefined)
const LAYERS: readonly OverlayId[] = ["terrain", "biomes", "elevation", "temperature", "moisture", "seasons", "fertility", "soil", "currents", "plates", "geology"]

// the page's sides the panels cover (page pixels): the planet's framed in the rest
const LEFT = 340, RIGHT = 280
const planet = usePlanetarium({
    bridge: bridge,
    place: "whole",
    active: computed(() => lab.knobs.value !== null),
    body: computed<PlanetariumBody>(() => lab.knobs.value ? { code: code.value, tuned: lab.knobs.value.revision, ...(parts.value ? { parts: parts.value } : {}) } : null),
    frame: ref({ left: LEFT, right: RIGHT }),
})
function painted() {
    const shown = layer.value
    planet.layer(shown === "terrain" ? null : { overlay: shown as Exclude<OverlayId, "terrain" | "weather"> })
}
watch(layer, painted)
// (a new body keeps no layer of the last's: painted again once it's asked for)
watch(() => lab.knobs.value?.revision, painted)

const share = computed(() => lab.making.value?.share ?? null)
</script>

<template>
    <div class="lab" :style="{ '--left': `${LEFT}px`, '--right': `${RIGHT}px` }">
        <Panel class="side" title="terragen">
            <div class="column">
                <Field v-model="draft" label="World code" mono @keydown.enter="code = draft.trim()">
                    <template #action><Button size="sm" @click="code = draft.trim()">Show</Button></template>
                </Field>
                <Pipeline :lab="lab" />
            </div>
        </Panel>
        <div class="bottom">
            <Panel title="stages">
                <Stages :bridge="bridge" :code="code" />
            </Panel>
            <Panel v-if="inspect.profile.value" title="profile">
                <Profile :profile="inspect.profile.value" />
            </Panel>
        </div>
        <div class="right">
            <Panel title="changes">
                <Changes :lab="lab" />
            </Panel>
            <Panel title="places">
                <Views :bridge="bridge" :code="code" />
            </Panel>
            <Panel title="here">
                <div class="column">
                    <Readout :reading="inspect.reading.value" />
                    <div class="row">
                        <Button size="sm" @click="inspect.line()">{{ inspect.lining.value ? (inspect.start.value ? "click its end" : "click its start") : "Profile a line" }}</Button>
                        <Button v-if="inspect.profile.value" size="sm" @click="inspect.clear()">clear</Button>
                    </div>
                    <Notice v-if="inspect.problem.value" tone="danger">{{ inspect.problem.value }}</Notice>
                </div>
            </Panel>
            <Panel title="view">
                <Look :bridge="bridge" />
            </Panel>
            <Panel title="parts">
                <Parts v-model="partsOff" :lab="lab" />
            </Panel>
            <Panel title="planet">
                <div class="column">
                    <Progress v-if="share !== null" :value="share" :label="`making it again${lab.tier.value ? ` (${lab.tier.value})` : ''}`" />
                    <p v-else class="status">{{ lab.knobs.value ? `shown: ${lab.knobs.value.showing}` : "waiting for the engine" }}</p>
                    <Notice v-if="planet.problem.value" tone="danger">{{ planet.problem.value }}</Notice>
                    <LayerRail v-model="layer" :ids="LAYERS" />
                </div>
            </Panel>
        </div>
    </div>
</template>

<style scoped>
.lab { position: fixed; inset: 0; display: grid; grid-template-columns: var(--left) minmax(0, 1fr) var(--right); gap: 0; padding: 12px; pointer-events: none; }
.lab > * { pointer-events: auto; min-width: 0; min-height: 0; }
.side { grid-column: 1; }
.right { grid-column: 3; display: flex; flex-direction: column; gap: 12px; min-height: 0; overflow: hidden auto; }
.column { display: flex; flex-direction: column; gap: 14px; min-width: 0; }
.bottom { grid-column: 2; align-self: end; margin: 0 12px; min-width: 0; }
.bottom:empty { pointer-events: none; }
.row { display: flex; gap: 6px; }
.status { margin: 0; color: var(--ink-faint); font-size: 0.7rem; }
</style>
