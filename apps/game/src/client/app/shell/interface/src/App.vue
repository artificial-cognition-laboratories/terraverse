<script setup lang="ts">
import { defineAsyncComponent, ref, watch } from "vue"
import { useBridge } from "./bridge/use.ts"
import FilmLayer from "./film/FilmLayer.vue"
import Hud from "./game/Hud.vue"
import InventoryScreen from "./game/inventory/InventoryScreen.vue"
import PauseScreen from "./game/PauseScreen.vue"
import MapScreen from "./game/map/MapScreen.vue"
import PaletteScreen from "./game/palette/PaletteScreen.vue"
import PanelScreen from "./game/mods/PanelScreen.vue"
import DeathScreen from "./game/DeathScreen.vue"
import DigScreen from "./game/dig/DigScreen.vue"
import { useStore } from "./game/store.ts"
import { useMusic } from "./music/index.ts"
import MainMenu from "./menu/MainMenu.vue"
import Friends from "./friends/Friends.vue"
import { Spinner } from "./kit/index.ts"
import type { LibraryOpen } from "./menu/library/icons.ts"

// the wiki brings three.js, so it and the library are their own chunks, kept off the first paint;
// fetched once the page is idle, so neither waits on its code the first time it's opened
const loadWiki = () => import("./wiki/WikiScreen.vue")
const loadLibrary = () => import("./menu/library/Library.vue")
const WikiScreen = defineAsyncComponent(loadWiki)
const Library = defineAsyncComponent(loadLibrary)
requestIdleCallback(() => { void loadWiki(); void loadLibrary() }, { timeout: 5000 })
const bridge = useBridge()
const store = useStore()
// the session's music: here at the root, so it plays on from the menu into a world and back
if (bridge.connected) useMusic()
// asked for from the popover (a friend's page, your account): the library opens on it, and forgets it once left
const libraryOpen = ref<LibraryOpen | null>(null)
watch(() => store.screen, (screen) => { if (screen !== "library") libraryOpen.value = null })
// dead, the death screen is up (its Respawn needs the cursor); whatever else was open, and again if it's closed
watch(() => [store.ui.death, store.screen] as const, ([death, screen]) => {
    // (in a world only: the screens are its; in the menu nothing answers them)
    if (store.mode !== "game") return
    if (death && screen !== "death") void bridge.send("screen.open", { name: "death" })
    if (!death && screen === "death") void bridge.send("screen.close", {})
})
// a mod's panel open (sprint 187): the panel screen is up for the cursor, death first. Esc closes the screen,
// and so the top panel with it; the next one, if any, has it again
watch(() => [store.ui.mod_panels ?? [], store.screen, store.ui.death] as const, ([panels, screen, death], before) => {
    if (death || store.mode !== "game") return
    const top = panels[panels.length - 1]
    if (top && screen === null) {
        const [was, wasScreen] = before ?? [[], null]
        if (wasScreen === "panel" && was.length === panels.length) {
            void bridge.send("ui.send", { name: "panel.close", payload: { mod: top.mod, id: top.id } })
            return
        }
        void bridge.send("screen.open", { name: "panel" })
    }
    if (!top && screen === "panel") void bridge.send("screen.close", {})
})
// a station open (sprint 200): the inventory screen is up, as the bench's, while the server says one's open. Shut
// (Esc, E), the server's told, and puts the grid back; walked away from, the server closes it and the screen goes
watch(() => [store.ui.station ?? null, store.screen] as const, ([station, screen], before) => {
    if (store.mode !== "game") return
    const [wasStation, wasScreen] = before ?? [null, null]
    if (station && screen === null) {
        if (wasScreen === "inventory" && wasStation) {
            void bridge.send("ui.send", { name: "station.close", payload: {} })
            return
        }
        void bridge.send("screen.open", { name: "inventory" })
    }
    if (!station && wasStation && screen === "inventory") void bridge.send("screen.close", {})
})
function openLibrary(to: LibraryOpen) {
    libraryOpen.value = to
    void bridge.send("screen.open", { name: "library" })
}
</script>

<template>
    <p v-if="!bridge.connected" class="detached">Not running inside the engine.</p>
    <!-- one branch for both: the menu stays as it was while its world is entered, and if it isn't -->
    <MainMenu v-else-if="store.mode === 'menu' || store.mode === 'entering'" :error="store.error" :entering="store.mode === 'entering' ? store.entering : null" @dismiss="store.error = null" />
    <!-- a shot has the camera: what's over its picture, and nothing of the game's -->
    <FilmLayer v-else-if="store.mode === 'game' && store.film" :film="store.film" />
    <template v-else-if="store.mode === 'game'">
        <Hud />
        <PauseScreen v-if="store.screen === 'pause'" />
        <MapScreen v-else-if="store.screen === 'map'" />
        <InventoryScreen v-else-if="store.screen === 'inventory'" />
        <PaletteScreen v-else-if="store.screen === 'palette'" />
        <DigScreen v-else-if="store.screen === 'dig'" />
        <DeathScreen v-else-if="store.screen === 'death'" />
        <PanelScreen v-else-if="store.screen === 'panel'" />
        <div v-else-if="store.screen === 'wiki'" class="whole"><WikiScreen place="game" @close="bridge.send('screen.close', {})" /></div>
        <!-- over the world, frosted as the menu's scene is; the search waits to be clicked, so L closes it again -->
        <div v-else-if="store.screen === 'library'" class="whole"><Library :autofocus="false" :open="libraryOpen" @close="bridge.send('screen.close', {})" /></div>
        <!-- the account corner's popover, over the world as in the menu; the full Online screen waits to be re-homed -->
        <Friends v-else-if="store.screen === 'online'" :account="store.account" :social="store.social" @close="bridge.send('screen.close', {})" @library="openLibrary" />
    </template>
    <!-- over the world's last frame, held frosted by the shell while it's saved (host/frame_blur.h: hold) -->
    <div v-else-if="store.mode === 'leaving'" class="leaving"><p><Spinner label="Saving the world" /> Saving the world</p></div>
</template>

<style scoped>
.whole { position: fixed; inset: 0; }
/* dim enough to read over, solid enough (≥ 40%) that the shell frosts the world under it */
.leaving { position: fixed; inset: 0; display: grid; place-items: center; background: rgb(4 7 11 / 0.55); }
/* no card: the words alone on the frosted world */
.leaving p { display: flex; gap: 0.75rem; align-items: center; margin: 0; color: var(--ink); font: 0.95rem var(--font-sans); text-shadow: 0 1px 2px rgb(0 0 0 / 0.6); }
.detached { padding: 24px; color: var(--ink-dim); background: var(--stone-0); height: 100%; margin: 0; }
</style>
