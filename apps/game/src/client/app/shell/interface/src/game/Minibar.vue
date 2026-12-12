<script setup lang="ts">
import { computed } from "vue"
import ItemSlot from "./ItemSlot.vue"
import { useStore } from "./store.ts"
import "./cell.css"

/**
 * The held tool's modes, over its hotbar slot (sprint 165): Alt and the wheel step through them, Alt and a number
 * picks one (client/world/tools/modes.h asks the server; this only shows what it says). A cutting tool's are its
 * cuts (the UI value "cut"): whole blocks, then each form in each size, drawn as the member it peels off.
 * A wheel of them: the chosen one over the slot, its neighbours either side, the rest round the back.
 */
const props = defineProps<{ held: string | null; slot: number }>()
const store = useStore()

type Mode = { key: string; name: string; icon: string | null; on: boolean }
const modes = computed((): Mode[] | null => {
    const cut = store.ui.cut
    if (!cut || !props.held || !(props.held in cut.tools)) return null
    const members = Object.keys(cut.members)
    const chosen = cut.chosen
    const whole: Mode = { key: "whole", name: "Whole", icon: null, on: chosen === null }
    return [whole, ...cut.forms.flatMap((f) => f.sizes.map((s): Mode => ({
        key: `${f.id}_${s.id}`,
        name: f.sizes.length > 1 ? `${f.name} ${s.name}` : f.name,
        // drawn as the member it gives, in the first wood the server lists it in
        icon: members.find((m) => m.startsWith(`core:${f.id}_${s.id}_`)) ?? null,
        on: chosen !== null && chosen.form === f.id && chosen.size === s.id,
    })))]
})
const at = computed(() => Math.max(0, modes.value?.findIndex((m) => m.on) ?? 0))
const name = computed(() => modes.value?.[at.value]?.name ?? "")

// each mode's place on the wheel: how far round from the chosen one, the short way (wrapping)
const SHOWN = 1 // either side
function offset(i: number): number {
    const n = modes.value?.length ?? 1
    let d = (i - at.value) % n
    if (d > n / 2) d -= n
    if (d < -n / 2) d += n
    return d
}
// over the slot's middle: the hotbar's padding and border, then a cell and its gap per slot (cell.css)
const left = computed(() => `calc(0.25rem + 1px + ${props.slot} * 3rem + 1.375rem)`)
</script>

<template>
    <div v-if="modes" class="minibar-row">
        <div class="minibar" :style="{ left: left }">
            <span class="name">{{ name }}</span>
            <div class="window">
                <div v-for="(m, i) in modes" :key="m.key" class="item-cell cell"
                    :class="{ selected: m.on, away: Math.abs(offset(i)) > SHOWN }"
                    :style="{ '--d': offset(i) }" :title="m.name">
                    <ItemSlot v-if="m.icon" :stack="{ item: m.icon, count: 1, wear: 0 }" />
                    <span v-else class="word">{{ m.name }}</span>
                </div>
            </div>
            <span class="count">{{ at + 1 }}/{{ modes.length }}</span>
        </div>
    </div>
</template>

<style scoped>
/* a row the hotbar's width, so the wheel can stand over the slot held */
.minibar-row { position: relative; height: 4.2rem; }
.minibar {
    position: absolute; bottom: 0.1rem; transform: translateX(-50%);
    display: flex; flex-direction: column; align-items: center; gap: 0.15rem;
}
.name { font: 9px var(--font-display); text-transform: uppercase; color: var(--ink); white-space: nowrap; }
.count { font: 7px var(--font-display); color: var(--ink-faint); }

/* three cells' room, in the hotbar's glass; the side ones dimmer and smaller */
.window {
    --c: 2.1rem; --gap: 0.2rem;
    position: relative; width: calc(var(--c) * 3 + var(--gap) * 4); height: calc(var(--c) + var(--gap) * 2);
    overflow: hidden;
    border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(4 7 11 / 0.72);
}
.cell {
    position: absolute; top: var(--gap); left: calc(50% - var(--c) / 2);
    width: var(--c); height: var(--c);
    transform: translateX(calc(var(--d) * (var(--c) + var(--gap)))) scale(0.82);
    opacity: 0.55;
    transition: transform 0.12s ease-out, opacity 0.12s ease-out;
}
.cell.selected { transform: translateX(0) scale(1); opacity: 1; }
/* round the back: moved there unseen, so a wrap never sweeps across */
.cell.away { opacity: 0; transition: none; }
.cell :deep(.slot) { --u: 0.1rem; }
/* a stack's weight means nothing here: it's a picture of what the cut gives */
.cell :deep(.weight) { display: none; }
.word { font: 7px var(--font-display); text-transform: uppercase; color: var(--ink-dim); }
</style>
