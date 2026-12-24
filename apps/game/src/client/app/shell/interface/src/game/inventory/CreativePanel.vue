<script setup lang="ts">
import { computed, nextTick, onBeforeUnmount, onMounted, ref, watch } from "vue"
import type { CreativeItem, SlotRef, Stack } from "../../bridge/index.ts"
import type { CarryHandle } from "./carry.ts"
import FormedBlock from "../FormedBlock.vue"
import { FORMS, forms, type FormName } from "../forms.ts"
import "../cell.css"

/**
 * The creative catalogue: every item by category, searchable, with the
 * search and the bin above, the screen's (InventoryScreen). Typing searches everything. A block that can be shaped
 * is followed by its slab and stairs, each taken as a block of its own.
 */
const props = defineProps<{ carry: CarryHandle; items: CreativeItem[]; category: string; query: string }>()
const emit = defineEmits<{
    hover: [over: { slot: SlotRef; stack: Stack | null } | { item: CreativeItem; form?: string | null } | null]
}>()

// Each block, then its slab and stairs, as blocks of their own (sprint 197): a search naming a form ("slate stairs")
// finds only that form
type Entry = { item: CreativeItem; form: FormName | null }
const shown = computed<Entry[]>(() => {
    const searched = forms.search(props.query)
    const q = searched.form ? searched.rest : props.query.trim().toLowerCase()
    const found = props.items.filter((item) => (q
        ? item.description.toLowerCase().includes(q) || item.item.toLowerCase().includes(q)
        : searched.form ? true : item.category === props.category))
    return found.flatMap((item): Entry[] => {
        const formed = item.formable && item.faces ? FORMS.map((f) => ({ item: item, form: f })) : []
        if (searched.form) return formed.filter((e) => e.form === searched.form)
        return [{ item: item, form: null }, ...formed]
    })
})

// the scrollbar: a hairline in the frame's padding beside the catalogue, not the browser's, which
// would take a gutter's width; lit while the catalogue moves
const catalogue = ref<HTMLElement | null>(null)
const thumb = ref<{ top: number; height: number } | null>(null)
const moving = ref(false)
let still: ReturnType<typeof setTimeout> | undefined
function measure() {
    const el = catalogue.value
    if (!el || el.scrollHeight <= el.clientHeight) { thumb.value = null; return }
    thumb.value = { top: el.scrollTop / el.scrollHeight * 100, height: el.clientHeight / el.scrollHeight * 100 }
}
function scrolled() {
    measure()
    moving.value = true
    clearTimeout(still)
    still = setTimeout(() => { moving.value = false }, 600)
}
// another tab or search: back to the top
watch(shown, () => nextTick(() => {
    if (catalogue.value) catalogue.value.scrollTop = 0
    measure()
}))
onMounted(measure)
onBeforeUnmount(() => clearTimeout(still))

function down(entry: Entry, e: MouseEvent) {
    if (e.button !== 0 && e.button !== 2) return
    props.carry.catalogue(entry.item, entry.form, e.button === 2 ? "right" : "left", e.shiftKey, e)
}
</script>

<template>
    <div class="creative">
        <div ref="catalogue" class="catalogue" @scroll="scrolled" @mousedown.self="carry.held.value && carry.bin()">
            <button v-for="e in shown" :key="`${e.item.item}:${e.form ?? ''}`" class="item-cell pickable" :aria-label="forms.describe(e.item.description, e.form)"
                @mousedown.prevent="down(e, $event)" @contextmenu.prevent
                @mouseenter="emit('hover', { item: e.item, form: e.form })" @mouseleave="emit('hover', null)">
                <FormedBlock v-if="e.form && e.item.faces" :faces="e.item.faces" :form="e.form" :label="forms.describe(e.item.description, e.form)" />
                <img v-else-if="e.item.icon" :src="e.item.icon" :alt="e.item.description" draggable="false">
                <span v-else>{{ e.item.description.slice(0, 2) }}</span>
            </button>
            <p v-if="!shown.length" class="empty">{{ query ? "Nothing matches." : "Nothing here yet." }}</p>
        </div>
        <i v-if="thumb" class="thumb" :class="{ lit: moving }" :style="{ top: `${thumb.top}%`, height: `${thumb.height}%` }" aria-hidden="true" />
    </div>
</template>

<style scoped>
.creative { position: relative; display: flex; flex-direction: column; height: 100%; }
/* nine across, six down, scrolling: the same size whatever the tab */
.catalogue { display: grid; grid-template-columns: repeat(9, 2.75rem); grid-auto-rows: 2.75rem; gap: 0.25rem;
    height: calc(2.75rem * 6 + 0.25rem * 5); overflow-y: auto; overflow-x: hidden; align-content: start; }
.catalogue::-webkit-scrollbar { display: none; }
.item-cell canvas { width: calc(var(--u) * 16); height: calc(var(--u) * 16); }
/* centred in the frame's right padding (InventoryScreen: .content, 0.25rem) */
.thumb { position: absolute; right: calc(-0.125rem - 1px); width: 2px; background: var(--glass-edge-hi); pointer-events: none;
    transition: background 120ms; }
.thumb.lit { background: var(--edge-lit-hi); }
.item-cell img { width: calc(var(--u) * 16); height: calc(var(--u) * 16); image-rendering: pixelated; }
.item-cell > span { font: 0.75rem var(--font-display); color: var(--ink); }
.empty { grid-column: 1 / -1; margin: 0; padding: 1rem; color: var(--ink-faint); font: 0.8rem var(--font-sans); }
</style>
