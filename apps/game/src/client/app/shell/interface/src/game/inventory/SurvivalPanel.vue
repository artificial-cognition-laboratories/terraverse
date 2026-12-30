<script setup lang="ts">
import { computed } from "vue"
import type { SlotRef, Stack } from "../../bridge/index.ts"
import { useStore } from "../store.ts"
import type { CarryHandle } from "./carry.ts"
import FigureWell from "../figure/FigureWell.vue"
import CraftGrid from "./CraftGrid.vue"
import Slot from "./Slot.vue"
import SlotGrid from "./SlotGrid.vue"

/**
 * The player's own inventory: what they wear beside their figure (drawn by the engine: FigureWell), the 2×2 crafting grid
 * (CraftGrid), and storage (the hotbar is the HUD's: InventoryScreen).
 */
const props = defineProps<{ carry: CarryHandle }>()
const emit = defineEmits<{ hover: [over: { slot: SlotRef; stack: Stack | null } | { note: string } | null] }>()
const store = useStore()
const lists = computed(() => props.carry.lists.value)
const row = computed(() => store.state.hotbar?.size ?? 9)
// what's worn (sprint 196): the engine's "worn" list, a slot each (modapi/worn), each empty one drawn with its outline.
// A world whose server is older has none: the slots are drawn, empty, saying so.
// Drawn head to foot; `slot` is its place in that list (worn::SLOTS: the hands came last).
const BODY = [
    { id: "head", slot: 0, label: "Head", path: "M3 1h3v1h1v3h-1v1h-3v-1h-1v-3h1zM2 7h5v1h-5z" },
    { id: "body", slot: 1, label: "Body", path: "M2 1h5v1h2v3h-2v4h-5v-4h-2v-3h2z" },
    { id: "hands", slot: 4, label: "Hands", path: "M2 1h1v2h1v-2h1v2h1v-1h1v4h1v-1h1v2h-1v1h-1v1h-5v-3h-1v-4h1z" },
    { id: "legs", slot: 2, label: "Legs", path: "M2 0h5v9h-2v-6h-1v6h-2z" },
    { id: "feet", slot: 3, label: "Feet", path: "M1 4h2v3h1v2h-3zM5 4h2v5h-2v-2h1z" },
]
const unworn = (label: string) => `${label} · nothing worn`
const worn = computed(() => lists.value?.worn?.stacks ?? null)
function lifted(index: number) {
    const h = props.carry.held.value, stack = worn.value?.[index]
    if (!h || h.from.list !== "worn" || h.from.index !== index || !stack) return 0
    return h.count ?? stack.count
}
</script>

<template>
    <div v-if="lists?.main && lists.craft" class="survival">
        <section class="top">
            <div class="body">
                <template v-for="b in BODY" :key="b.id">
                    <Slot v-if="worn && worn[b.slot]" :stack="worn[b.slot] ?? null" :lifted="lifted(b.slot)" data-list="worn" :data-index="b.slot"
                        @press="(button, shift, event) => carry.slot({ list: 'worn', index: b.slot }, worn![b.slot] ?? null, button, shift, event)"
                        @hover="(inside) => emit('hover', inside ? { slot: { list: 'worn', index: b.slot }, stack: worn![b.slot] ?? null } : null)" />
                    <div v-else class="item-cell worn" :aria-label="unworn(b.label)" data-list="worn" :data-index="b.slot"
                        @mousedown.prevent="worn && carry.slot({ list: 'worn', index: b.slot }, null, $event.button === 2 ? 'right' : 'left', $event.shiftKey, $event)"
                        @contextmenu.prevent
                        @mouseenter="emit('hover', { note: unworn(b.label) })" @mouseleave="emit('hover', null)">
                        <svg viewBox="0 0 9 9" shape-rendering="crispEdges" aria-hidden="true"><path fill="currentColor" :d="b.path" /></svg>
                    </div>
                </template>
            </div>
            <FigureWell class="figure" />
            <div class="crafting">
                <CraftGrid :carry="carry" :side="2" @hover="emit('hover', $event)" />
            </div>
        </section>
        <SlotGrid list="main" :stacks="lists.main.stacks" :columns="row" :start="row" :held="carry.held.value"
            @press="carry.slot" @hover="emit('hover', $event)" />
    </div>
</template>

<style scoped>
/* as tight as the hotbar: a cell's gap between everything. Along the top, five cells tall: what's worn
   in a column, the figure's well beside it, then the crafting */
.survival { display: flex; flex-direction: column; gap: 0.25rem; }
.top { display: flex; gap: 0.25rem; height: calc(2.75rem * 5 + 0.25rem * 4); }
.body { display: flex; flex-direction: column; gap: 0.25rem; }
.worn svg { width: calc(var(--u) * 11); height: calc(var(--u) * 11); color: rgb(231 237 244 / 0.12); }
.figure { flex: none; width: calc(2.75rem * 3 + 0.25rem * 2); }
.crafting { display: flex; flex: 1; align-items: center; justify-content: center; border: 1px solid rgb(231 237 244 / 0.06); border-radius: var(--radius); }
</style>
