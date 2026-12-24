<script setup lang="ts">
import { computed } from "vue"
import type { SlotRef, Stack } from "../../bridge/index.ts"
import type { CarryHandle } from "./carry.ts"
import Slot from "./Slot.vue"

/**
 * The crafting grid, as Minecraft's: things put in, what they make shown beside, taken by clicking it (shift: as
 * many as can be made, into the inventory). The engine's craft list is 3 × 3: the inventory shows its top-left
 * 2 × 2 (`side` 2), a bench all of it (sprint 200). What the grid makes is the engine's (craftpreview).
 */
const props = defineProps<{ carry: CarryHandle; side: 2 | 3 }>()
const emit = defineEmits<{ hover: [over: { slot: SlotRef; stack: Stack | null } | null] }>()
const WIDTH = 3 // the craft list's, whatever's shown of it
const lists = computed(() => props.carry.lists.value)
const indices = computed(() => Array.from({ length: props.side * props.side }, (_, i) => Math.floor(i / props.side) * WIDTH + i % props.side))
const result = computed(() => lists.value?.craftpreview?.stacks[0] ?? null)
function lifted(index: number, stack: Stack | null) {
    const h = props.carry.held.value
    if (!h || h.from.list !== "craft" || h.from.index !== index || !stack) return 0
    return h.count ?? stack.count
}
const at = (list: string, index: number): SlotRef => ({ list: list, index: index })
</script>

<template>
    <div v-if="lists?.craft" class="craft-row">
        <div class="grid" :style="{ gridTemplateColumns: `repeat(${side}, auto)` }">
            <Slot v-for="i in indices" :key="i" :stack="lists.craft.stacks[i] ?? null" :lifted="lifted(i, lists.craft.stacks[i] ?? null)"
                data-list="craft" :data-index="i"
                @press="(button, shift, event) => carry.slot(at('craft', i), lists!.craft!.stacks[i] ?? null, button, shift, event)"
                @hover="(inside) => emit('hover', inside ? { slot: at('craft', i), stack: lists!.craft!.stacks[i] ?? null } : null)" />
        </div>
        <svg class="arrow" viewBox="0 0 11 7" shape-rendering="crispEdges" aria-hidden="true">
            <path fill="currentColor" d="M0 3h7v-3h1v1h1v1h1v1h1v1h-1v1h-1v1h-1v1h-1v-3h-7z" />
        </svg>
        <Slot :stack="result" result data-list="craftpreview" :data-index="0"
            @press="(button, shift, event) => carry.slot(at('craftpreview', 0), result, button, shift, event)"
            @hover="(inside) => emit('hover', inside ? { slot: at('craftpreview', 0), stack: result } : null)" />
    </div>
</template>

<style scoped>
.craft-row { display: flex; align-items: center; gap: 1rem; }
.grid { display: grid; gap: 0.25rem; }
.arrow { width: 1.4rem; height: 0.9rem; color: var(--ink-faint); }
</style>
