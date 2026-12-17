<script setup lang="ts">
import { computed, ref } from "vue"
import { Button, Field, ListEmpty, SearchBox, Segmented } from "../../kit/index.ts"
import type { FaunagenTemper } from "../../bridge/faunagen"
import type { FaunagenHandle } from "./faunagen.ts"

/**
 * The game's creatures (sprint 177): the whole list @terraverse/fauna declares, edited from the lab. Open puts one
 * on the bench; Save keeps the bench as it; New keeps the bench as another. Rename and remove are each a second
 * click: what a world has changes with them.
 */
const props = defineProps<{ lab: FaunagenHandle }>()
const filter = ref("")
const named = ref("")
const renaming = ref<{ from: string; to: string } | null>(null)
const removing = ref<string | null>(null)

const tempers = [{ value: "calm" as const, label: "calm" }, { value: "shy" as const, label: "shy" }, { value: "defensive" as const, label: "fights" }, { value: "hostile" as const, label: "hostile" }]
const setTemper = (name: string, temper: FaunagenTemper | null) => { if (temper) props.lab.change("faunagen.species.temper", { name: name, temper: temper }) }
const editing = computed(() => props.lab.state.value?.editing ?? null)
const shown = computed(() => {
    const words = filter.value.trim().toLowerCase()
    return (props.lab.species.value ?? []).filter((s) => !words || s.name.includes(words) || s.preset.includes(words) || s.plan.includes(words))
})
async function create() {
    const name = named.value.trim()
    await props.lab.change("faunagen.species.create", name ? { name: name } : {})
    named.value = ""
}
async function rename() {
    if (!renaming.value) return
    const { from, to } = renaming.value
    if (to.trim() && to.trim() !== from) await props.lab.change("faunagen.species.rename", { from: from, to: to.trim() })
    renaming.value = null
}
async function remove(name: string) {
    if (removing.value !== name) {
        removing.value = name
        return
    }
    removing.value = null
    await props.lab.change("faunagen.species.remove", { name: name })
}
</script>

<template>
    <div class="species">
        <div class="bench">
            <template v-if="editing">
                <span class="open">» {{ editing.name }} <small>{{ editing.changed ? "changed on the bench" : "saved" }}</small></span>
                <Button variant="primary" :disabled="!editing.changed" @click="lab.change('faunagen.species.save', {})">Save</Button>
            </template>
            <span v-else class="none">No creature open: Open one to change it, or keep the bench as a new one.</span>
            <div class="new">
                <Field v-model="named" label="New creature" placeholder="its name, or its preset's" @keydown.enter="create" />
                <Button @click="create">+ New from bench</Button>
            </div>
        </div>
        <div class="head">
            <span class="count">{{ lab.species.value?.length ?? "…" }} in the game</span>
            <SearchBox v-model="filter" label="Find a creature" placeholder="name, preset or plan" />
        </div>
        <ListEmpty v-if="lab.species.value && !lab.species.value.length">None: the game has no creatures. Keep the bench as one, or add a favourite.</ListEmpty>
        <ul>
            <li v-for="s in shown" :key="s.name" :class="{ on: editing?.name === s.name }">
                <img v-if="s.thumb" :src="s.thumb" alt="">
                <span v-else class="nothumb">…</span>
                <div class="about">
                    <span v-if="renaming?.from !== s.name" class="title">{{ s.name }} <small>{{ s.preset }} · {{ s.plan }}</small></span>
                    <input v-else v-model="renaming.to" class="rename" spellcheck="false" @keydown.enter="rename" @keydown.escape="renaming = null" @blur="rename">
                    <span class="swatches">
                        <i :style="{ background: s.colours.back }" title="back" />
                        <i :style="{ background: s.colours.belly }" title="belly" />
                        <small v-if="s.from">from {{ s.from }}</small>
                    </span>
                    <Segmented :model-value="s.temper" :options="tempers" size="sm" @update:model-value="(t) => setTemper(s.name, t)" />
                    <div class="actions">
                        <Button size="sm" @click="lab.change('faunagen.species.open', { name: s.name })">Open</Button>
                        <Button size="sm" @click="renaming = { from: s.name, to: s.name }">Rename</Button>
                        <Button size="sm" variant="danger" @click="remove(s.name)">{{ removing === s.name ? "Remove from game?" : "Remove" }}</Button>
                    </div>
                </div>
            </li>
        </ul>
    </div>
</template>

<style scoped>
.species { display: flex; flex-direction: column; gap: 10px; min-width: 0; }
.bench { display: flex; flex-direction: column; gap: 6px; padding-bottom: 10px; border-bottom: 1px solid var(--glass-edge); }
.open { overflow: hidden; color: var(--accent-hi); font-size: 0.8rem; white-space: nowrap; text-overflow: ellipsis; }
.none { color: var(--ink-faint); font-size: 0.72rem; }
.new { display: flex; flex-direction: column; gap: 6px; }
.head { display: flex; flex-direction: column; gap: 6px; }
.count { color: var(--ink-faint); font: 0.66rem var(--font-display); text-transform: uppercase; }
ul { display: flex; flex-direction: column; gap: 8px; margin: 0; padding: 0; list-style: none; }
li { display: flex; gap: 8px; min-width: 0; padding: 4px; border: 1px solid transparent; border-radius: var(--radius); }
li.on { border-color: var(--accent-hi); background: var(--accent-lo); }
img, .nothumb { flex: none; width: 64px; height: 64px; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
.nothumb { display: grid; place-items: center; color: var(--ink-faint); }
.about { display: flex; flex-direction: column; gap: 4px; min-width: 0; flex: 1; }
.title { overflow: hidden; font-size: 0.76rem; white-space: nowrap; text-overflow: ellipsis; }
small { color: var(--ink-faint); }
.rename { min-width: 0; height: 1.6rem; padding: 0 0.4rem; border: 1px solid var(--edge-lit-hi); border-radius: var(--radius); background: rgb(4 7 11 / 0.6); color: var(--ink); font-size: 0.74rem; outline: none; }
.swatches { display: flex; align-items: center; gap: 3px; min-width: 0; font-size: 0.66rem; white-space: nowrap; }
.swatches i { width: 10px; height: 10px; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
.swatches small { margin-left: 4px; overflow: hidden; text-overflow: ellipsis; }
.actions { display: flex; flex-wrap: wrap; gap: 4px; }
</style>
