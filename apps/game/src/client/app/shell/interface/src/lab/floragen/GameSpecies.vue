<script setup lang="ts">
import { computed, ref } from "vue"
import { Button, Field, ListEmpty, SearchBox } from "../../kit/index.ts"
import { FLORA_PLACES } from "../../wiki/flora.ts"
import type { FloragenHandle } from "./floragen.ts"

/**
 * The game's plant species (sprint 178): the whole list @terraverse/flora declares, edited from the lab. Open puts
 * one on the bench (at the site the bench is at); Save keeps the bench as it; New keeps the bench as another. Rename
 * and remove are each a second click: what a world grows changes with them.
 */
const props = defineProps<{ lab: FloragenHandle }>()
const filter = ref("")
const named = ref("")
const renaming = ref<{ from: string; to: string } | null>(null)
const removing = ref<string | null>(null)

const editing = computed(() => props.lab.state.value?.editing ?? null)
const shown = computed(() => {
    const words = filter.value.trim().toLowerCase()
    return (props.lab.species.value ?? []).filter((s) => !words || s.name.includes(words) || s.kind.includes(words))
})
async function create(sibling: boolean) {
    const name = named.value.trim()
    await props.lab.change("floragen.species.create", { ...(name ? { name: name } : {}), sibling: sibling })
    named.value = ""
}
async function rename() {
    if (!renaming.value) return
    const { from, to } = renaming.value
    if (to.trim() && to.trim() !== from) await props.lab.change("floragen.species.rename", { from: from, to: to.trim() })
    renaming.value = null
}
async function remove(name: string) {
    if (removing.value !== name) {
        removing.value = name
        return
    }
    removing.value = null
    await props.lab.change("floragen.species.remove", { name: name })
}
</script>

<template>
    <div class="species">
        <div class="bench">
            <template v-if="editing">
                <span class="open">» {{ editing.name }} <small>{{ editing.changed ? "changed on the bench" : "saved" }}</small></span>
                <Button variant="primary" :disabled="!editing.changed" @click="lab.change('floragen.species.save', {})">Save</Button>
            </template>
            <span v-else class="none">No species open: Open one to change it, or keep the bench as a new one.</span>
            <div class="new">
                <Field v-model="named" label="New species" placeholder="its name, or its own" @keydown.enter="create(false)" />
                <div class="buttons">
                    <Button @click="create(false)">+ New from bench</Button>
                    <Button v-if="editing" :title="`grows where ${editing.name} grows, in one family`" @click="create(true)">+ Sibling of {{ editing.name }}</Button>
                </div>
            </div>
        </div>
        <div class="head">
            <span class="count">{{ lab.species.value?.length ?? "…" }} in the game</span>
            <SearchBox v-model="filter" label="Find a species" placeholder="name or kind" />
        </div>
        <ListEmpty v-if="lab.species.value && !lab.species.value.length">None: the game grows no plants. Keep the bench as one, or add a favourite.</ListEmpty>
        <ul>
            <li v-for="s in shown" :key="s.name" :class="{ on: editing?.name === s.name }">
                <img v-if="s.thumb" :src="s.thumb" alt="">
                <span v-else class="nothumb">…</span>
                <div class="about">
                    <span v-if="renaming?.from !== s.name" class="title">{{ s.name }} <small>{{ s.kind }}</small></span>
                    <input v-else v-model="renaming.to" class="rename" spellcheck="false" @keydown.enter="rename" @keydown.escape="renaming = null" @blur="rename">
                    <span class="swatches">
                        <i :style="{ background: s.colours.leaf }" title="leaf" />
                        <i :style="{ background: s.colours.bloom }" title="bloom" />
                        <i :style="{ background: s.colours.fruit }" title="fruit" />
                        <small v-if="s.family">family {{ s.family }}</small>
                        <small v-if="s.from">from {{ s.from }}</small>
                    </span>
                    <div class="actions">
                        <Button size="sm" @click="lab.change('floragen.species.open', { name: s.name, sites: FLORA_PLACES.map((p) => p.site) })">Open</Button>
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
.buttons { display: flex; flex-wrap: wrap; gap: 4px; }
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
