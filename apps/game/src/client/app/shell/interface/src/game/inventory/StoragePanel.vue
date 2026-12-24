<script setup lang="ts">
import { computed } from "vue"
import type { SlotRef, Stack } from "../../bridge/index.ts"
import { useStore } from "../store.ts"
import type { CarryHandle } from "./carry.ts"
import SlotGrid from "./SlotGrid.vue"

/**
 * A store open (sprint 201: a chest, a wardrobe): its own slots over the player's storage, as Minecraft's (the
 * hotbar is the HUD's: InventoryScreen). Its slots are the engine's node inventory, `store`; until the engine's
 * sent them, nothing's drawn. A big store's rows scroll, four in view, so the frame keeps its size.
 */
defineProps<{ carry: CarryHandle }>()
const emit = defineEmits<{ hover: [over: { slot: SlotRef; stack: Stack | null } | null] }>()
const store = useStore()
const row = computed(() => store.state.hotbar?.size ?? 9)
</script>

<template>
    <div v-if="carry.lists.value?.main" class="storing">
        <section class="store">
            <SlotGrid v-if="carry.lists.value.store" list="store" :stacks="carry.lists.value.store.stacks"
                :columns="carry.lists.value.store.width || 9" :held="carry.held.value"
                @press="carry.slot" @hover="emit('hover', $event)" />
        </section>
        <SlotGrid list="main" :stacks="carry.lists.value.main.stacks" :columns="row" :start="row" :held="carry.held.value"
            @press="carry.slot" @hover="emit('hover', $event)" />
    </div>
</template>

<style scoped>
/* as the bench's: a cell's gap between everything; its slots in their own hairline box, four cells tall */
.storing { display: flex; flex-direction: column; gap: 0.25rem; }
.store { display: flex; align-items: flex-start; justify-content: center; height: calc(2.75rem * 4 + 0.25rem * 3);
    overflow-y: auto; overflow-x: hidden; border: 1px solid rgb(231 237 244 / 0.06); border-radius: var(--radius); }
</style>
