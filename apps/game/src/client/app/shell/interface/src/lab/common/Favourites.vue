<script setup lang="ts" generic="About">
import { ref } from "vue"
import { Button, Field, ListEmpty } from "../../kit/index.ts"
import { Copier } from "../../kit/copy.ts"
import type { ShelfHandle } from "./types.ts"

/**
 * A lab's favourites (its candidates.json): what's on the bench kept with a note, each with its thumbnail. Open
 * puts one back on the bench; copy puts it on the clipboard as the file has it; add to game (a lab that can) makes it
 * part of the game, `about`'s `game` saying what it's there as. `about` says what each is.
 */
const props = defineProps<{
    lab: ShelfHandle<About>
    about: (about: About) => { title: string; small: string; game?: string | null }
    placeholder: string
    empty: string
}>()
const emit = defineEmits<{ open: [id: string] }>()
const note = ref("")
const notes = ref<Record<string, string>>({}) // a note being edited, by id
const copier = Copier()
const copied = ref<string | null>(null)
async function keep() {
    await props.lab.favourite(note.value.trim())
    note.value = ""
}
async function copy(id: string) {
    const text = await props.lab.entry(id)
    if (text === null) return
    copied.value = id
    await copier.copy(text)
}
async function saveNote(id: string) {
    const text = notes.value[id]
    if (text === undefined) return
    await props.lab.note(id, text)
    delete notes.value[id]
}
</script>

<template>
    <div class="favourites">
        <div class="keep">
            <Field v-model="note" label="Note" :placeholder="placeholder" @keydown.enter="keep" />
            <Button variant="primary" @click="keep">★ Favourite</Button>
        </div>
        <ListEmpty v-if="lab.favourites.value && !lab.favourites.value.length">{{ empty }}</ListEmpty>
        <ul>
            <li v-for="f in [...(lab.favourites.value ?? [])].reverse()" :key="f.id">
                <img v-if="f.thumb" :src="f.thumb" alt="">
                <span v-else class="nothumb">…</span>
                <div class="about">
                    <span class="title">{{ f.id }} {{ about(f.about).title }} <small>{{ about(f.about).small }}</small></span>
                    <input class="note" :value="notes[f.id] ?? f.note" placeholder="a note" spellcheck="false"
                        @input="notes[f.id] = ($event.target as HTMLInputElement).value" @blur="saveNote(f.id)" @keydown.enter="saveNote(f.id)">
                    <div class="actions">
                        <Button size="sm" @click="emit('open', f.id)">Open</Button>
                        <Button size="sm" @click="copy(f.id)">{{ copied === f.id && copier.state.value === "copied" ? "Copied" : copied === f.id && copier.state.value === "failed" ? "Failed" : "Copy" }}</Button>
                        <Button v-if="lab.toGame" size="sm" @click="lab.toGame(f.id)">{{ about(f.about).game ? "Update in game" : "Add to game" }}</Button>
                        <Button size="sm" variant="danger" @click="lab.remove(f.id)">Remove</Button>
                    </div>
                    <span v-if="about(f.about).game" class="game">» in game as {{ about(f.about).game }}</span>
                </div>
            </li>
        </ul>
    </div>
</template>

<style scoped>
.favourites { display: flex; flex-direction: column; gap: 12px; min-width: 0; }
.keep { display: flex; flex-direction: column; gap: 6px; }
ul { display: flex; flex-direction: column; gap: 10px; margin: 0; padding: 0; list-style: none; }
li { display: flex; gap: 8px; min-width: 0; }
img, .nothumb { flex: none; width: 72px; height: 72px; border: 1px solid var(--glass-edge); border-radius: var(--radius); }
.nothumb { display: grid; place-items: center; color: var(--ink-faint); }
.about { display: flex; flex-direction: column; gap: 4px; min-width: 0; flex: 1; }
.title { overflow: hidden; font-size: 0.74rem; white-space: nowrap; text-overflow: ellipsis; }
small { color: var(--ink-faint); }
.note { min-width: 0; height: 1.7rem; padding: 0 0.4rem; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(4 7 11 / 0.6); color: var(--ink); font-size: 0.72rem; outline: none; }
.note:focus { border-color: var(--edge-lit-hi); }
.actions { display: flex; flex-wrap: wrap; gap: 4px; }
.game { overflow: hidden; color: var(--accent-hi); font-size: 0.68rem; white-space: nowrap; text-overflow: ellipsis; }
</style>
