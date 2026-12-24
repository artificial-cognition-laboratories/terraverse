<script setup lang="ts">
import { computed } from "vue"
import type { SlotRef, Stack } from "../../bridge/index.ts"
import { useStore } from "../store.ts"
import type { CarryHandle } from "./carry.ts"
import CraftGrid from "./CraftGrid.vue"
import SlotGrid from "./SlotGrid.vue"

/**
 * A crafting bench open (sprint 200): the whole 3 × 3 grid over the player's storage, as Minecraft's (the hotbar is
 * the HUD's: InventoryScreen). Shown in creative too: a bench is the world's, not the mode's.
 */
defineProps<{ carry: CarryHandle }>()
const emit = defineEmits<{ hover: [over: { slot: SlotRef; stack: Stack | null } | null] }>()
const store = useStore()
const row = computed(() => store.state.hotbar?.size ?? 9)
</script>

<template>
    <div v-if="carry.lists.value?.main" class="bench">
        <section class="crafting">
            <CraftGrid :carry="carry" :side="3" @hover="emit('hover', $event)" />
        </section>
        <SlotGrid list="main" :stacks="carry.lists.value.main.stacks" :columns="row" :start="row" :held="carry.held.value"
            @press="carry.slot" @hover="emit('hover', $event)" />
    </div>
</template>

<style scoped>
/* as the survival panel: a cell's gap between everything; the grid in its own hairline box, four cells tall */
.bench { display: flex; flex-direction: column; gap: 0.25rem; }
.crafting { display: flex; align-items: center; justify-content: center; height: calc(2.75rem * 4 + 0.25rem * 3);
    border: 1px solid rgb(231 237 244 / 0.06); border-radius: var(--radius); }
</style>
