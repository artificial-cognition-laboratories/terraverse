<script setup lang="ts">
import { computed, ref, watch } from "vue"
import type { MatterBlendKind, MatterState } from "../bridge/index.ts"
import { useBridge } from "../bridge/use.ts"
import { ListEmpty, ListGroup, ListItem, WorkbenchColumns } from "../kit/index.ts"
import { ENVIRONMENTS } from "../matter/environments.ts"
import PhaseDiagram from "../matter/PhaseDiagram.vue"
import Structure from "../matter/Structure.vue"
import type { SandboxSpec } from "../bridge/index.ts"
import { useTable, useWiki } from "./nav.ts"
import { AIR } from "./demos.ts"
import SceneStage from "./SceneStage.vue"
import TableSection from "./TableSection.vue"

/**
 * Matter: every substance the engine knows, its structure in 3D, its phase
 * diagram (choose a temperature and pressure, or a world, and the engine
 * says what state it's in), the blends made of them (rocks, soils, glass...), the periodic table,
 * and the reactions each one takes part in.
 */
const bridge = useBridge()
const wiki = useWiki()
const table = useTable()

const chosen = computed<string>({ get: () => wiki.state.chosen.matter ?? "table", set: (id) => { wiki.state.chosen.matter = id } })
const rock = ref<string | null>(null)
const substance = computed(() => table.byId.get(chosen.value) ?? null)
const pickedRock = computed(() => table.blends.find((r) => r.id === rock.value) ?? null)
const matches = (text: string) => text.toLowerCase().includes(wiki.search.value.trim().toLowerCase())
const groups = computed(() => [
    { label: "Elements", items: table.substances.filter((s) => s.kind === "element" && matches(`${s.name} ${s.formula} ${s.id}`)) },
    { label: "Compounds", items: table.substances.filter((s) => s.kind === "compound" && matches(`${s.name} ${s.formula} ${s.id}`)) },
])
const KINDS: { kind: MatterBlendKind; label: string }[] = [
    { kind: "rock", label: "Rocks" }, { kind: "sediment", label: "Sediments" }, { kind: "soil", label: "Soils" },
    { kind: "clay", label: "Clays" }, { kind: "organic", label: "Organic" }, { kind: "ceramic", label: "Ceramics" },
    { kind: "binder", label: "Binders" }, { kind: "glass", label: "Glass" }, { kind: "metal", label: "Metals" },
]
const blendGroups = computed(() => KINDS.map((k) => ({
    label: k.label,
    items: table.blends.filter((b) => b.kind === k.kind && matches(`${b.name} ${b.origin ?? ""} ${b.kind} ${b.id}`)),
})).filter((g) => g.items.length > 0))
// the reactions it's made by, and the ones that use it
const madeBy = computed(() => table.reactions.filter((r) => chosen.value in r.products))
const usedIn = computed(() => table.reactions.filter((r) => chosen.value in r.reactants))

const marker = ref({ t: 288, p: 101325 })
const reading = ref<{ state: MatterState; boils_at: number | null; melts_at: number | null } | null>(null)
let asking = false, again = false
async function ask() {
    if (!substance.value) return
    if (asking) { again = true; return }
    asking = true
    reading.value = await bridge.send("matter.state", { id: substance.value.id, t: marker.value.t, p: marker.value.p })
    asking = false
    if (again) { again = false; ask() }
}
watch([chosen, marker], ask, { deep: true, immediate: true })

function pick(id: string) { chosen.value = id; rock.value = null }

// a block of it, in the conditions chosen: the engine says what it does there
const scene = ref<SandboxSpec | null>(null)
let settling = 0
watch([chosen, marker], () => {
    clearTimeout(settling)
    settling = window.setTimeout(() => {
        const s = substance.value
        scene.value = s ? { size: [3, 2, 3], ambient: marker.value.t, pressure: marker.value.p, air: AIR,
            blocks: [{ at: [1, 0, 1], node: `core:${s.id}`, temperature: marker.value.t, hold: true }] } : null
    }, scene.value ? 150 : 0)
}, { deep: true, immediate: true })
const substanceName = (id: string) => table.byId.get(id)?.name ?? id
function mineralColour(id: string) {
    let h = 0
    for (const c of id) h = (h * 31 + c.charCodeAt(0)) % 360
    return `hsl(${h} 45% 55%)`
}
const celsius = (k: number) => `${Math.round(k)} K · ${Math.round(k - 273.15)} °C`
const pressure = (p: number) => p >= 1e9 ? `${(p / 1e9).toPrecision(3)} GPa` : p >= 1e6 ? `${(p / 1e6).toPrecision(3)} MPa`
    : p >= 1e3 ? `${(p / 1e3).toPrecision(3)} kPa` : `${p.toPrecision(3)} Pa`
</script>

<template>
    <!-- open always: the table fills the area as a scene does, its own night behind it (TableSection) -->
    <WorkbenchColumns open>
        <template #list>
            <ListItem :on="chosen === 'table' && !rock" @click="pick('table')">Periodic table</ListItem>
            <ListGroup v-for="g in groups" v-show="g.items.length" :key="g.label" :title="g.label">
                <ListItem v-for="s in g.items" :key="s.id" :on="chosen === s.id && !rock" @click="pick(s.id)">
                    <template #lead>{{ s.formula }}</template>{{ s.name }}
                </ListItem>
            </ListGroup>
            <ListGroup v-for="g in blendGroups" :key="g.label" :title="g.label">
                <ListItem v-for="r in g.items" :key="r.id" :on="rock === r.id" @click="rock = r.id">
                    <template v-if="r.origin" #lead>{{ r.origin.slice(0, 4) }}</template>{{ r.name }}
                </ListItem>
            </ListGroup>
            <ListEmpty v-if="wiki.search.value && !groups.some((g) => g.items.length) && !blendGroups.length">No matches.</ListEmpty>
        </template>

        <template #content>
            <TableSection v-if="chosen === 'table' && !rock" />
            <SceneStage v-else :spec="scene" :speed="1">
                <template #corner><Structure v-if="substance" :structure="substance.structure" :elements="table.bySymbol" class="model" /></template>
                <template #facts>
            <template v-if="pickedRock">
                <h4>{{ pickedRock.name }} <span class="dim">{{ pickedRock.origin ?? pickedRock.kind }}</span></h4>
                <p class="copy">{{ pickedRock.note }}</p>
                <div class="bar">
                    <span v-for="(share, id) in pickedRock.parts" :key="id" :style="{ flexGrow: share, background: mineralColour(String(id)) }"
                        :title="`${substanceName(String(id))} ${Math.round(share * 100)}%`" />
                </div>
                <ul class="minerals">
                    <li v-for="(share, id) in pickedRock.parts" :key="id">
                        <span class="dot" :style="{ background: mineralColour(String(id)) }" />
                        <button class="link" @click="pick(String(id))">{{ substanceName(String(id)) }}</button>
                        <span class="dim">{{ Math.round(share * 100) }}%</span>
                    </li>
                </ul>
                <p class="dim">A blend of substances by mass: what it melts into and what it gives when smelted come from these.</p>
            </template>
            <template v-else-if="substance">
                <h4>{{ substance.name }} <span class="dim">{{ substance.formula }}</span></h4>
                <p class="copy">{{ substance.note }}</p>
                <div class="here">
                    <span>{{ celsius(marker.t) }} · {{ pressure(marker.p) }}</span>
                    <strong v-if="reading" :class="reading.state">{{ reading.state }}</strong>
                    <span v-if="reading?.boils_at" class="dim">boils at {{ Math.round(reading.boils_at) }} K here</span>
                    <span v-if="reading?.melts_at" class="dim">melts at {{ Math.round(reading.melts_at) }} K here</span>
                </div>
                <div class="diagram"><PhaseDiagram v-model="marker" :substance="substance" /></div>
                <div class="worlds">
                    <button v-for="env in ENVIRONMENTS" :key="env.label" @click="marker = { t: env.t, p: env.p }">{{ env.label }}</button>
                </div>
                <details><summary>Properties</summary>
                <dl>
                    <div><dt>Molar mass</dt><dd>{{ substance.molar_mass.toFixed(2) }} g/mol</dd></div>
                    <div><dt>Triple point</dt><dd>{{ Math.round(substance.triple[0]) }} K · {{ pressure(substance.triple[1]) }}</dd></div>
                    <div><dt>Critical point</dt><dd>{{ Math.round(substance.critical[0]) }} K · {{ pressure(substance.critical[1]) }}</dd></div>
                    <div v-if="substance.boil"><dt>Boils at 1 atm</dt><dd>{{ celsius(substance.boil) }}</dd></div>
                    <div v-else-if="substance.sublime"><dt>Sublimes at 1 atm</dt><dd>{{ celsius(substance.sublime) }}</dd></div>
                    <div><dt>Density</dt><dd>{{ substance.density.solid }} solid · {{ substance.density.liquid }} liquid kg/m³</dd></div>
                    <div><dt>Conducts heat</dt><dd>{{ substance.conductivity.solid }} solid · {{ substance.conductivity.liquid }} liquid W/(m·K)</dd></div>
                    <div v-if="substance.hardness"><dt>Hardness</dt><dd>{{ substance.hardness }} Mohs</dd></div>
                    <div><dt>Latent heat</dt><dd>{{ substance.fusion }} melt · {{ substance.vaporization }} boil kJ/mol</dd></div>
                </dl>
                <p v-if="substance.approximate" class="dim">Some of these numbers are estimates.</p>
                </details>

                <template v-if="madeBy.length">
                    <h5>Made by</h5>
                    <div class="links"><button v-for="r in madeBy" :key="r.id" class="link" @click="wiki.go('reactions', r.id)">{{ r.name }}</button></div>
                </template>
                <template v-if="usedIn.length">
                    <h5>Used in</h5>
                    <div class="links"><button v-for="r in usedIn" :key="r.id" class="link" @click="wiki.go('reactions', r.id)">{{ r.name }}</button></div>
                </template>
            </template>
                </template>
            </SceneStage>
        </template>
    </WorkbenchColumns>
</template>

<style scoped>
.model { width: 170px; height: 150px; }
.here { display: flex; flex-wrap: wrap; gap: 6px 12px; align-items: baseline; padding: 8px 10px; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(4 7 11 / 0.6); font-size: 11px; }
.here strong { font: 14px var(--font-display); text-transform: uppercase; }
.solid { color: #8fb6e8; } .liquid { color: #40b8ec; } .gas { color: #d9b07a; } .supercritical { color: #c99be0; }
.diagram { flex: none; height: 210px; }
summary { cursor: pointer; color: var(--ink-faint); font: 11px var(--font-display); text-transform: uppercase; letter-spacing: 0.12em; }
details dl { margin-top: 8px !important; }
.worlds { display: flex; flex-wrap: wrap; gap: 6px; }
.worlds button { border: 1px solid var(--glass-edge); border-radius: var(--radius); background: var(--glass); padding: 3px 7px; font: 10px var(--font-display); text-transform: uppercase; color: var(--ink-dim); }
.worlds button:hover { color: var(--ink); }
.bar { display: flex; height: 18px; border: 1px solid var(--glass-edge); border-radius: var(--radius); overflow: hidden; }
.bar span { min-width: 2px; }
.minerals { list-style: none; margin: 0; padding: 0; display: grid; gap: 4px; }
.minerals li { display: grid; grid-template-columns: 10px 1fr auto; gap: 8px; align-items: center; font-size: 12px; }
.dot { width: 10px; height: 10px; }
</style>
