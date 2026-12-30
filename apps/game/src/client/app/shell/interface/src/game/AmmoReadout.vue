<script setup lang="ts">
import { computed } from "vue"
import type { UiValues } from "../bridge"
import { useStore } from "./store"

/**
 * A gun held (sprint 154; a shooter's corner since 187): the gun, its rounds as cartridges standing in a row
 * (lit while loaded, an outline once spent, amber when few are left), what's loaded large, what's carried beside
 * it. A belt, too many to stand in rows, is a bar. Empty, it says R; loading, it says so. All of it as the server tells it: nothing's counted here.
 */
const props = defineProps<{ held: UiValues["arms.held"] }>()
const store = useStore()

const info = computed(() => store.items[props.held.gun] ?? null)
const LOW = 0.25 // of a magazine: few enough left to warn
const ROW = 15   // rounds a row: a carbine's magazine is two
const MOST = 60  // stood up one by one: past it, a bar
const rounds = computed(() => Array.from({ length: props.held.magazine }, (_, i) => i < props.held.loaded))
const low = computed(() => props.held.loaded > 0 && props.held.loaded <= Math.max(1, Math.floor(props.held.magazine * LOW)))
const state = computed(() => props.held.reloading ? "loading" : props.held.loaded === 0 ? (props.held.endless || props.held.carried > 0 ? "R to load" : "no rounds") : null)
</script>

<template>
    <div class="ammo" :class="{ low: low, empty: held.loaded === 0 }">
        <div class="gun">
            <img v-if="info?.icon" :src="info.icon" alt="" draggable="false">
            <span class="name">{{ info?.description ?? held.gun }}</span>
            <span v-if="state" class="state" :class="{ loading: held.reloading }">{{ state }}</span>
        </div>
        <div class="count">
            <div v-if="held.magazine > MOST" class="belt"><i :style="{ width: `${100 * held.loaded / held.magazine}%` }" /></div>
            <div v-else-if="held.magazine > 1" class="rounds" :style="{ '--row': Math.min(ROW, held.magazine) }">
                <i v-for="(full, i) in rounds" :key="i" :class="{ full: full }" />
            </div>
            <strong>{{ held.loaded }}</strong>
            <span class="carried">/ {{ held.endless ? '∞' : held.carried }}</span>
        </div>
    </div>
</template>

<style scoped>
.ammo {
    display: grid;
    gap: 0.35rem;
    padding: 0.5rem 0.7rem 0.55rem;
    background: var(--glass);
    border: 1px solid var(--glass-edge);
    border-radius: var(--radius);
    box-shadow: var(--sheen);
}
.gun { display: flex; align-items: center; gap: 0.45rem; min-width: 0; }
.gun img { width: 1.6rem; height: 1.6rem; image-rendering: pixelated; }
.name { color: var(--ink-dim); font: 0.6rem/1 var(--font-display); text-transform: uppercase; white-space: nowrap; }
.state { margin-left: auto; padding-left: 0.6rem; color: var(--danger); font: 0.6rem/1 var(--font-display); text-transform: uppercase; white-space: nowrap; }
.state.loading { color: var(--accent-hi); }
.count { display: flex; align-items: flex-end; gap: 0.6rem; }
/* each round a cartridge stood up: its case, its rounded tip */
.rounds { display: grid; grid-template-columns: repeat(var(--row), 0.3rem); gap: 0.22rem 0.18rem; margin-bottom: 0.2rem; }
.rounds i {
    width: 0.3rem;
    height: 0.85rem;
    border: 1px solid var(--glass-edge-hi);
    border-radius: 0.15rem 0.15rem 1px 1px;
}
.rounds i.full { background: var(--accent-hi); border-color: var(--accent-hi); box-shadow: 0 0 4px var(--accent-glow); }
.belt { width: 7rem; height: 0.85rem; margin-bottom: 0.2rem; border: 1px solid var(--glass-edge-hi); border-radius: 1px; }
.belt i { display: block; height: 100%; background: var(--accent-hi); }
.low .belt i { background: var(--warn); }
.low .rounds i.full { background: var(--warn); border-color: var(--warn); box-shadow: none; }
strong { color: var(--ink); font: 600 1.6rem/1 var(--font); font-variant-numeric: tabular-nums; }
.low strong { color: var(--warn); }
.empty strong { color: var(--danger); }
.carried { color: var(--ink-faint); font: 0.85rem/1.3 var(--font); font-variant-numeric: tabular-nums; white-space: nowrap; }
</style>
