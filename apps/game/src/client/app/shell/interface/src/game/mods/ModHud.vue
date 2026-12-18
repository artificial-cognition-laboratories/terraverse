<script setup lang="ts">
/**
 * What mods show (sprint 185): their HUD pieces, each anchor's stacked in mod load order (as the engine
 * sends them), the prompt the player looks at, and toasts. The game lays it all out; none of it takes input.
 */
import { computed, ref, watch } from "vue"
import { Progress, Toast } from "../../kit"
import type { ModPiece } from "../../bridge"
import { useStore } from "../store.ts"
import ModFrame from "./ModFrame.vue"
import StockPiece from "./StockPiece.vue"

const store = useStore()
const ANCHORS: ModPiece["at"][] = ["top-left", "top", "top-right", "left", "crosshair", "right", "bottom-left", "bottom", "bottom-right"]
const at = computed(() => {
    const out = new Map<ModPiece["at"], ModPiece[]>(ANCHORS.map(a => [a, []]))
    for (const piece of store.ui.mod_hud ?? []) out.get(piece.at)?.push(piece)
    return out
})
const prompt = computed(() => store.ui.prompt)

// each toast for its seconds, a few at once
const toasts = ref<{ n: number; text: string; seconds: number }[]>([])
watch(() => store.ui.toast, toast => {
    if (!toast) return
    toasts.value = [...toasts.value.slice(-2), toast]
    setTimeout(() => { toasts.value = toasts.value.filter(t => t.n !== toast.n) }, toast.seconds * 1000)
})
</script>

<template>
    <div class="mods">
        <div v-for="anchor in ANCHORS" :key="anchor" :class="['anchor', anchor]">
            <template v-for="piece in at.get(anchor)" :key="`${piece.mod}/${piece.id}`">
                <StockPiece v-if="piece.as.startsWith('ui:')" :piece="piece" />
                <ModFrame v-else :piece="piece" />
            </template>
        </div>
        <div v-if="prompt" class="prompt">
            <span><kbd>F</kbd> {{ prompt.hold > 0 ? "Hold" : "Press" }}: {{ prompt.text }}<template v-if="prompt.cost"> · {{ prompt.cost }}</template></span>
            <Progress v-if="prompt.hold > 0 && prompt.progress > 0" :value="prompt.progress" />
        </div>
        <div class="toasts">
            <Toast v-for="t in toasts" :key="t.n" :text="t.text" :seconds="t.seconds" />
        </div>
    </div>
</template>

<style scoped>
.mods { position: fixed; inset: 0; pointer-events: none; }
.anchor { position: absolute; display: flex; flex-direction: column; gap: 0.4rem; min-width: 0; }
.top-left { top: 1rem; left: 1rem; align-items: flex-start; }
.top { top: 1rem; left: 50%; transform: translateX(-50%); align-items: center; }
.top-right { top: 4rem; right: 1rem; align-items: flex-end; }
.left { top: 50%; left: 1rem; transform: translateY(-50%); align-items: flex-start; }
.crosshair { top: calc(50% + 2rem); left: 50%; transform: translateX(-50%); align-items: center; }
.right { top: 50%; right: 1rem; transform: translateY(-50%); align-items: flex-end; }
.bottom-left { bottom: 1rem; left: 1rem; align-items: flex-start; }
.bottom { bottom: 7rem; left: 50%; transform: translateX(-50%); align-items: center; }
.bottom-right { bottom: 1rem; right: 1rem; align-items: flex-end; }

.prompt {
    position: absolute;
    top: calc(50% + 4.5rem);
    left: 50%;
    transform: translateX(-50%);
    display: grid;
    gap: 0.3rem;
    justify-items: center;
    padding: 0.35rem 0.8rem;
    background: var(--glass);
    border: 1px solid var(--glass-edge);
    border-radius: var(--radius);
    box-shadow: var(--sheen);
    color: var(--ink);
    font: 0.8rem/1.3 var(--font);
    white-space: nowrap;
}
kbd { padding: 0 0.3rem; border: 1px solid var(--glass-edge); border-radius: var(--radius); color: var(--accent-hi); font: inherit; }
.toasts { position: absolute; top: 22%; left: 50%; transform: translateX(-50%); display: grid; gap: 0.4rem; justify-items: center; }
</style>
