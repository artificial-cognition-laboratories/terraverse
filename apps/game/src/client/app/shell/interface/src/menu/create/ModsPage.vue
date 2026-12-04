<script setup lang="ts">
import { computed, onMounted, reactive, ref, watch } from "vue"
import type { RegistryListing } from "../../bridge/index.ts"
import { useCache } from "../../cache/index.ts"
import PixelIcon from "../../game/PixelIcon.vue"
import { Cover, KeptNote, ListEmpty, Notice, SearchBox, Segmented, Spinner } from "../../kit/index.ts"
import { format } from "../library/format.ts"
import { search } from "../library/search.ts"
import type { WorldDraftHandle } from "./draft.ts"
import { experience } from "./experiences.ts"

/**
 * The new world's mods as one list: what's in the world first (what its mode brings, then what
 * you've added), then the rest of the registry, all under one search.
 */
const props = defineProps<{ draft: WorldDraftHandle }>()

type Show = "all" | "added" | "more"
const SHOWS = [
    { value: "all", label: "All" },
    { value: "added", label: "In this world" },
    { value: "more", label: "Not added" },
] as const satisfies readonly { value: Show; label: string }[]
type Row = { name: string; listing: RegistryListing | null; state: "base" | "added" | "more" }

const base = computed(() => experience(props.draft.mode))
const results = useCache().cached("registry.search")
const query = ref("")
const show = ref<Show>("all")
// every listing seen, so an added mod keeps its title and line when the search moves on
const seen = reactive(new Map<string, RegistryListing>())
watch(() => results.data.value?.listings, (listings) => { for (const l of listings ?? []) seen.set(l.name, l) })
let typing: ReturnType<typeof setTimeout> | undefined
watch(query, (q) => { clearTimeout(typing); typing = setTimeout(() => void ask(q.trim()), 250) })
onMounted(() => ask(""))

const matches = (name: string) => {
    const q = query.value.trim().toLowerCase()
    const l = seen.get(name)
    return !q || [name, l?.title ?? "", l?.description ?? ""].some((text) => text.toLowerCase().includes(q))
}
const rows = computed<Row[]>(() => {
    const inWorld = new Set([...base.value.mods, ...props.draft.mods])
    const mine: Row[] = [
        ...base.value.mods.map((name) => ({ name: name, listing: seen.get(name) ?? null, state: "base" as const })),
        ...props.draft.mods.map((name) => ({ name: name, listing: seen.get(name) ?? null, state: "added" as const })),
    ].filter((row) => matches(row.name))
    const more: Row[] = (results.data.value?.listings ?? [])
        .filter((l) => !inWorld.has(l.name))
        .map((l) => ({ name: l.name, listing: l, state: "more" }))
    return show.value === "added" ? mine : show.value === "more" ? more : [...mine, ...more]
})
// what each row's mark says: in by its mode (fixed), added by you, or there to add
const MARKS = {
    base: { rows: ["..KKK..", ".K...K.", ".K...K.", "KKKKKKK", "KKK.KKK", "KKK.KKK", "KKKKKKK"], palette: { K: "#8a96a3" } },
    added: { rows: [".......", "......K", ".....KK", "K...KK.", "KK.KK..", ".KKK...", "..K...."], palette: { K: "#63a3e9" } },
    more: { rows: [".......", "...K...", "...K...", ".KKKKK.", "...K...", "...K...", "......."], palette: { K: "#8a96a3" } },
} as const
const TITLES = { base: "Comes with the mode", added: "In this world: click to remove", more: "Add to this world" } as const
const count = computed(() => base.value.mods.length + props.draft.mods.length)

function ask(q: string) {
    return results.run(search.from({ query: q, type: "mod" }))
}
function toggle(row: Row) {
    if (row.state === "base") return
    props.draft.mods = row.state === "added" ? props.draft.mods.filter((n) => n !== row.name) : [...props.draft.mods, row.name]
}
</script>

<template>
    <div class="mods-page">
        <div class="tools">
            <SearchBox v-model="query" autofocus label="Search mods" placeholder="Search mods…" />
            <Segmented v-model="show" :options="SHOWS" size="sm" />
        </div>
        <p class="dim">{{ count }} in this world. What you add downloads when you press Create and stays at that version; mods that shape the land or add blocks are fixed once the world is made.</p>

        <Spinner v-if="results.busy.value && !rows.length" />
        <KeptNote v-if="results.problem.value && results.at.value !== null" :at="results.at.value" :problem="results.problem.value" />
        <Notice v-else-if="results.problem.value" tone="danger">{{ results.problem.value }}</Notice>

        <div class="list">
            <button v-for="row in rows" :key="row.name" type="button" class="row" :class="row.state" :disabled="row.state === 'base'"
                :title="TITLES[row.state]" :aria-pressed="row.state !== 'more'" @click="toggle(row)">
                <Cover class="thumb" :seed="row.name" :image="row.listing?.banner ?? null" :width="13" />
                <span class="copy">
                    <strong>{{ row.listing?.title ?? format.bare(row.name) }}</strong>
                    <span class="chips">
                        <span v-if="row.state === 'base'" class="chip">With {{ base.title }}</span>
                        <span v-else-if="row.state === 'added'" class="chip lit">Added</span>
                        <span v-if="row.listing?.official" class="chip lit">Official</span>
                        <span v-if="row.listing" class="chip">v{{ row.listing.latestVersion }}</span>
                    </span>
                    <small>{{ row.listing?.description ?? row.name }}</small>
                </span>
                <PixelIcon class="mark" v-bind="MARKS[row.state]" style="--u: 2px" />
            </button>
        </div>
        <ListEmpty v-if="results.data.value && !rows.length">{{ query.trim() ? `No mods match “${query.trim()}”.` : show === "more" ? "Nothing else on the registry yet." : "No mods." }}</ListEmpty>
    </div>
</template>

<style scoped>
.mods-page { display: flex; flex-direction: column; gap: 12px; min-width: 0; }
.tools { display: grid; gap: 8px; }
.dim { margin: 0; color: var(--ink-dim); font-size: 11px; line-height: 1.5; }
.list { display: grid; min-width: 0; }
.row { display: grid; grid-template-columns: 52px minmax(0, 1fr) auto; align-items: center; gap: 0.75rem; width: 100%; min-width: 0; padding: 0.55rem 0; border: 0; background: none; color: var(--ink); text-align: left; transition: background 0.1s; }
.row:not(:disabled):hover strong { color: var(--accent-hi); }
.row:disabled { cursor: default; }
.copy { display: flex; flex-direction: column; gap: 0.3rem; min-width: 0; }
strong { overflow: hidden; font: 400 0.75rem var(--font-display); letter-spacing: 0.04em; text-transform: uppercase; text-overflow: ellipsis; white-space: nowrap; }
.chips { display: flex; flex-wrap: wrap; gap: 0.2rem 0.6rem; min-width: 0; }
.chip { color: var(--ink-dim); font: 0.58rem var(--font-display); text-transform: uppercase; white-space: nowrap; }
.chip.lit { color: var(--accent-hi); }
small { overflow: hidden; color: var(--ink-faint); font-size: 0.68rem; text-overflow: ellipsis; white-space: nowrap; }
.thumb { width: 52px; height: 52px; border-radius: var(--radius); } /* 13 art pixels at 4px: whole pixels, edge to edge */
.mark { flex: none; display: block; }
</style>
