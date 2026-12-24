<script setup lang="ts">
import { computed } from "vue"
import type { SlotRef, Stack } from "../../bridge/index.ts"
import { useStore } from "../store.ts"
import type { CarryHandle } from "./carry.ts"
import SlotGrid from "./SlotGrid.vue"

/**
 * A kiln or a furnace open (sprint 201): what's fired over its fuel, the fire between them, and what it made past
 * the arrow, over the player's storage. Its slots are the engine's node inventory (`fire_in`, `fuel`, `fire_out`),
 * its glow the engine's (server/runtime/players/stations: the fuel left, how far the thing in it has fired); until the
 * engine's sent them, nothing's drawn.
 */
const props = defineProps<{ carry: CarryHandle; oven: { kind: "kiln" | "furnace"; burn: number; fired: number } }>()
const emit = defineEmits<{ hover: [over: { slot: SlotRef; stack: Stack | null } | null] }>()
const store = useStore()
const row = computed(() => store.state.hotbar?.size ?? 9)
const lists = computed(() => props.carry.lists.value)
const title = computed(() => props.oven.kind === "kiln" ? "Kiln" : "Furnace")
</script>

<template>
    <div v-if="lists?.main" class="firing">
        <section v-if="lists.fire_in && lists.fuel && lists.fire_out" class="oven" :aria-label="title">
            <div class="feed">
                <SlotGrid list="fire_in" :stacks="lists.fire_in.stacks" :columns="1" :held="carry.held.value"
                    @press="carry.slot" @hover="emit('hover', $event)" />
                <!-- the fuel left of the piece burning, as a flame burning down -->
                <div class="flame" role="meter" aria-label="Fuel" :aria-valuenow="Math.round(oven.burn * 100)">
                    <div class="lit" :style="{ height: `${oven.burn * 100}%` }" />
                </div>
                <SlotGrid list="fuel" :stacks="lists.fuel.stacks" :columns="1" :held="carry.held.value"
                    @press="carry.slot" @hover="emit('hover', $event)" />
            </div>
            <!-- how far the thing in it has fired -->
            <div class="arrow" role="progressbar" aria-label="Firing" :aria-valuenow="Math.round(oven.fired * 100)">
                <div class="done" :style="{ width: `${oven.fired * 100}%` }" />
            </div>
            <SlotGrid list="fire_out" :stacks="lists.fire_out.stacks" :columns="1" :held="carry.held.value"
                @press="carry.slot" @hover="emit('hover', $event)" />
        </section>
        <SlotGrid list="main" :stacks="lists.main.stacks" :columns="row" :start="row" :held="carry.held.value"
            @press="carry.slot" @hover="emit('hover', $event)" />
    </div>
</template>

<style scoped>
/* as the store's: its slots in their own hairline box, four cells tall */
.firing { display: flex; flex-direction: column; gap: 0.25rem; }
.oven { display: flex; align-items: center; justify-content: center; gap: 1.5rem; height: calc(2.75rem * 4 + 0.25rem * 3);
    border: 1px solid rgb(231 237 244 / 0.06); border-radius: var(--radius); }
.feed { display: flex; flex-direction: column; align-items: center; gap: 0.25rem; }
.flame { position: relative; width: 0.75rem; height: 1.5rem; display: flex; align-items: flex-end;
    background: var(--glass); border: 1px solid var(--glass-edge); border-radius: var(--radius); overflow: hidden; }
.lit { width: 100%; background: #e0883a; }
.arrow { position: relative; width: 3rem; height: 0.75rem; background: var(--glass); border: 1px solid var(--glass-edge);
    border-radius: var(--radius); overflow: hidden; }
.done { height: 100%; background: var(--accent-hi); }
</style>
