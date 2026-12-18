<script setup lang="ts">
/**
 * Mods' panels (sprint 187), centred over the world: each in the game's own frame, its title and ×, the
 * mod's piece in it. The last opened is on top and the only one that takes input. What a panel asks for,
 * and the player closing it, go to the server: the mod decides, and the panel shows what it's sent next.
 */
import { computed } from "vue"
import type { ModPanel, ModPiece } from "../../bridge"
import { useBridge } from "../../bridge/use.ts"
import { Button, Panel } from "../../kit"
import { useStore } from "../store.ts"
import ModFrame from "./ModFrame.vue"

const bridge = useBridge()
const store = useStore()
const panels = computed(() => store.ui.mod_panels ?? [])

// (a panel's piece, as a frame shows one: its anchor is the game's frame, not the HUD's)
const asPiece = (p: ModPanel): ModPiece => ({ mod: p.mod, id: p.id, at: "crosshair", as: p.as, props: p.props })

function asked(p: ModPanel, name: string, args: unknown[]) {
    void bridge.send("ui.send", { name: "panel.event", payload: { mod: p.mod, id: p.id, name: name, args: args } })
}
function close(p: ModPanel) {
    void bridge.send("ui.send", { name: "panel.close", payload: { mod: p.mod, id: p.id } })
}
</script>

<template>
    <div class="panels">
        <Panel
            v-for="(p, i) in panels"
            :key="`${p.mod}/${p.id}`"
            :title="p.title || p.as.split(':').pop()"
            :class="['panel', { under: i < panels.length - 1 }]"
        >
            <template #actions><Button variant="ghost" size="sm" @click="close(p)">Close</Button></template>
            <ModFrame :piece="asPiece(p)" @event="(name, args) => asked(p, name, args)" />
        </Panel>
    </div>
</template>

<style scoped>
.panels { position: fixed; inset: 0; display: grid; place-items: center; }
.panel { grid-area: 1 / 1; max-width: min(90vw, 60rem); max-height: 85vh; overflow: auto; }
/* one under another waits its turn: seen, never pressed */
.under { pointer-events: none; opacity: 0.5; }
</style>
