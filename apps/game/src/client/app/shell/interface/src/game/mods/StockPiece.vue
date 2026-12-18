<script setup lang="ts">
/**
 * One of the game's own HUD pieces a mod shows (`ui:counter` …), drawn from the kit by its props. The
 * engine checked nothing of the props past their being JSON, the runtime checked their shape: still,
 * what isn't there is drawn as nothing rather than guessed.
 */
import { computed } from "vue"
import { Meter, Panel, Readout } from "../../kit"
import type { ModPiece } from "../../bridge"

const props = defineProps<{ piece: ModPiece }>()
const p = computed(() => props.piece.props)
const text = (v: unknown) => (typeof v === "string" ? v : typeof v === "number" ? String(v) : "")
const rows = computed(() => {
    const list: unknown[] = Array.isArray(p.value.rows) ? p.value.rows : []
    return list.map(r => Array.isArray(r) ? [text(r[0]), text(r[1])] : ["", ""])
})
const counter = computed(() => [{ label: text(p.value.label), value: `${text(p.value.value)}${p.value.unit ? ` ${text(p.value.unit)}` : ""}` }])
const share = computed(() => (typeof p.value.value === "number" ? p.value.value : 0))
</script>

<template>
    <Readout v-if="piece.as === 'ui:counter'" :items="counter" />
    <div v-else-if="piece.as === 'ui:bar'" class="bar"><Meter :value="share" :max="1" :label="text(p.label)" /></div>
    <div v-else-if="piece.as === 'ui:text'" class="line">{{ text(p.text) }}</div>
    <Panel v-else-if="piece.as === 'ui:list' || piece.as === 'ui:summary'" :title="text(p.title) || undefined" class="list">
        <dl>
            <template v-for="(row, i) in rows" :key="i">
                <dt>{{ row[0] }}</dt>
                <dd>{{ row[1] }}</dd>
            </template>
        </dl>
    </Panel>
</template>

<style scoped>
.bar { width: 12rem; }
.line {
    padding: 0.3rem 0.7rem;
    background: var(--glass);
    border: 1px solid var(--glass-edge);
    border-radius: var(--radius);
    box-shadow: var(--sheen);
    color: var(--ink);
    font: 0.8rem/1.3 var(--font);
    white-space: nowrap;
}
.list { min-width: 12rem; }
dl { display: grid; grid-template-columns: minmax(0, 1fr) auto; gap: 0.2rem 1rem; margin: 0; }
dt { color: var(--ink-faint); min-width: 0; }
dd { margin: 0; color: var(--ink); font-variant-numeric: tabular-nums; text-align: right; }
</style>
