<script setup lang="ts">
import { computed, ref } from "vue"
import { BridgeError } from "../bridge/index.ts"
import { useBridge } from "../bridge/use.ts"
import { Button, Notice } from "../kit/index.ts"
import { useStore } from "./store.ts"

/**
 * Dead (sprint 186): who did it, and Respawn; or, held by a mod (a round to wait out), its reason and no
 * button. The server decides: the page asks, and the screen goes when the engine says they're up.
 */
const bridge = useBridge()
const store = useStore()
const death = computed(() => store.ui.death)
// a species reads as its last word ("fauna:zombie": a zombie); a player as their name
const by = computed(() => {
    const who = death.value?.by
    if (!who) return null
    return who.includes(":") ? `a ${who.split(":").pop()!.replace(/_/g, " ")}` : who
})
const problem = ref<string | null>(null)
async function respawn() {
    problem.value = null
    try {
        await bridge.send("player.respawn", {})
    } catch (e) {
        if (!(e instanceof BridgeError) || !e.refused) throw e
        problem.value = e.message
    }
}
</script>

<template>
    <div v-if="death" class="death">
        <p class="kicker">» You died</p>
        <h1>{{ by ? `Killed by ${by}` : "You died" }}</h1>
        <p v-if="death.held" class="held">{{ death.held }}</p>
        <Button v-else variant="primary" size="lg" @click="respawn">Respawn »</Button>
        <Notice v-if="problem" tone="danger">{{ problem }}</Notice>
    </div>
</template>

<style scoped>
/* over the world, dimmed red-dark: still the world behind, but nothing to do in it */
.death { position: fixed; inset: 0; display: grid; place-content: center; justify-items: center; gap: 1rem;
    background: radial-gradient(ellipse at center, rgb(40 6 8 / 0.55), rgb(7 11 17 / 0.8)); }
.kicker { margin: 0; color: var(--accent-hi); font: 0.6rem var(--font-display); text-transform: uppercase; letter-spacing: 0.08em; }
h1 { margin: 0; color: var(--ink); font: 400 clamp(1.6rem, 4vw, 2.6rem) var(--font-display); text-transform: uppercase; }
.held { margin: 0; color: var(--ink-dim); font: 0.95rem/1.5 var(--font-sans); }
</style>
