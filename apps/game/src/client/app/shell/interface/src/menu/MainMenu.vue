<script setup lang="ts">
import { defineAsyncComponent, onBeforeUnmount, ref, watch } from "vue"
import Corner from "../account/Corner.vue"
import Friends from "../friends/Friends.vue"
import { BridgeError } from "../bridge/index.ts"
import { useBridge } from "../bridge/use.ts"
import PixelIcon from "../game/PixelIcon.vue"
import { IconTile, onEscape, Progress, Spinner } from "../kit/index.ts"
import Attributions from "./Attributions.vue"
import CreateWorld from "./create/CreateWorld.vue"
import Home from "./Home.vue"
import Library from "./library/Library.vue"
import type { LibraryOpen } from "./library/icons.ts"
import Online from "../online/Online.vue"
import Settings from "./Settings.vue"
import { SHOT, type Screen } from "./screens.ts"
import type { Loading, PlanetariumShot, SystemWire, UpdateCheck } from "../bridge/index.ts"
import WorldSelect from "./WorldSelect.vue"
import { useStore } from "../game/store.ts"
import { PendingJoin } from "./pendingJoin.ts"

// the wiki brings three.js: loaded when first opened
const WikiScreen = defineAsyncComponent(() => import("../wiki/WikiScreen.vue"))

// entering: a world on its way (src/shell/entering.h): Play shows it; any other screen (a world entered from the command line) has it in a corner
const props = withDefaults(defineProps<{ error: string | null; entering?: Loading | null }>(), { entering: null })
defineEmits<{ dismiss: [] }>()

const store = useStore()
const friends = ref(false)
const screen = ref<Screen>(store.hop ? "worlds" : "home")
const seedCode = ref<string | null>(null)
const bridge = useBridge()
const pendingJoin = PendingJoin({ bridge: bridge, store: store })
// the picture behind the menu (src/planetarium/shot.h), the screen's own (SHOT)
const scene = (shot: PlanetariumShot | null) => bridge.send("planetarium.scene", { shot, seconds: 2.5 })
    .catch((error) => console.error("planetarium.scene", error))
watch(() => SHOT[screen.value], scene, { immediate: true })
// where a world was left for (the palette's #, a game's Play): Play shown, entering it at once
if (store.hop) {
    const hop = store.hop
    store.hop = null
    const going = "game" in hop ? bridge.send("games.play", { name: hop.game }) : bridge.send("play", { path: hop.world })
    going.catch((error: unknown) => { store.error = `Couldn't enter it: ${error instanceof Error ? error.message : String(error)}` })
}
// a world that wasn't entered: the menu's host is new, and has none of what it was told
watch(() => store.mode, (mode, was) => { if (mode === "menu" && was === "entering") void scene(SHOT[screen.value]) })
onBeforeUnmount(() => scene(null))
// null until the engine answers; a failed check still names the running version. Asked only
// once the menu is really up: going straight into a world (--go) passes through here with no
// menu host to answer it
const update = ref<UpdateCheck | null>(null)
watch(() => store.mode, (mode) => {
    if (mode === "menu" && !update.value) void bridge.send("update.check", {}).then(answer => { update.value = answer })
}, { immediate: true })
const REPO = "https://github.com/artificial-cognition-laboratories/terraverse"

// the system a new world's draft starts from: the engine's, asked once
const home = ref<SystemWire | null>(null)
const homeProblem = ref<string | null>(null)
async function create() {
    if (!home.value) {
        try {
            home.value = await bridge.send("system.home", {})
        } catch (error) {
            // shown on the menu: the create screen can't open without it
            homeProblem.value = error instanceof Error ? error.message : String(error)
            console.error("system.home", error)
            return
        }
    }
    screen.value = "create"
}
function go(next: Screen) {
    if (props.entering) return back(next)
    if (next === "create") {
        seedCode.value = null
        return void create()
    }
    if (next !== "library") libraryOpen.value = null
    screen.value = next
}
// A world on its way: leaving its screen stops it (entering.cancel), and once the menu's back (its verbs
// answered again: shell/bridge/menu.cpp) the screen asked for opens. Refused: it got there first.
const after = ref<Screen | null>(null)
function back(next: Screen) {
    after.value = next
    bridge.send("entering.cancel", {}).catch((error) => {
        after.value = null
        if (!(error instanceof BridgeError && error.refused)) console.error("entering.cancel", error)
    })
}
watch(() => store.mode, (mode) => {
    if (mode !== "menu" || after.value === null) return
    const next = after.value
    after.value = null
    go(next)
})
// (the other screens leave on Esc themselves)
onEscape(() => { if (props.entering && screen.value === "home") back("home") })

// asked for from the popover (a friend's page, your account): the library opens on it
const libraryOpen = ref<LibraryOpen | null>(null)
function openLibrary(to: LibraryOpen) {
    friends.value = false
    go("library")
    libraryOpen.value = to
}

// a 9×9 pictogram for the workshop row: an open book
const WIKI_ICON = {
    rows: [".........", "BBBB.BBBB", "BPPB.BPPB", "BPLB.BLPB", "BPPB.BPPB", "BPLB.BLPB", "BPPB.BPPB", "BBBBBBBBB", "....B...."],
    palette: { B: "#c9d4dc", P: "#f0ead8", L: "#8a8478" },
} as const
const CREDITS_ICON = {
    rows: ["..CCCCC..", ".C.....C.", "C..CCC..C", "C.C...C.C", "C.C.C.C.C", "C.C...C.C", "C..CCC..C", ".C.....C.", "..CCCCC.."],
    palette: { C: "#c9d4dc" },
} as const
</script>

<template>
    <!-- a world on its way: the screen stays live, and leaving it stops it (back) -->
    <main class="menu">
        <div v-if="homeProblem" class="error" role="alert">
            <span><strong>Can't start a world:</strong> {{ homeProblem }}</span>
            <button @click="homeProblem = null">✕</button>
        </div>
        <div v-if="error && screen !== 'worlds'" class="error" role="alert">
            <span><strong>Session ended:</strong> {{ error }}</span>
            <button @click="$emit('dismiss')">✕</button>
        </div>

        <Progress v-if="entering && screen !== 'worlds'" class="entering" :value="entering.share"
            :label="entering.stages.find((stage) => stage.state === 'running')?.label ?? 'Starting'" />

        <Home v-if="screen === 'home'" @go="go" />
        <WorldSelect v-else-if="screen === 'worlds'" :entering="entering" :error="error" @go="go" @dismiss="$emit('dismiss')" />
        <CreateWorld v-else-if="screen === 'create' && home" :initial-code="seedCode" :home="home" :entering="entering !== null" @go="go" />
        <Settings v-else-if="screen === 'settings'" @go="go" />
        <Library v-else-if="screen === 'library'" :open="libraryOpen" @close="go('home')" />
        <Online v-else-if="screen === 'online'" @close="go('home')" />
        <Attributions v-else-if="screen === 'attributions'" @go="go" />
        <WikiScreen v-else-if="screen === 'wiki'" place="menu" @close="go('home')" />

        <!-- the home screen's corners -->
        <div v-if="screen === 'home'" class="corners">
            <!-- (joining a friend is the menu's to answer: not while a world's on its way) -->
            <Corner :account="store.account" :social="store.social" :inert="entering !== null" @open="friends = !friends" />
            <Friends v-if="friends && entering === null" :account="store.account" :social="store.social" @close="friends = false" @library="openLibrary" />
            <!-- the workshop: places to see the engine's building blocks and mechanics -->
            <nav class="tools" aria-label="Workshop">
                <IconTile label="Wiki — what everything is made of, and how it behaves" side="left" @click="go('wiki')">
                    <PixelIcon :rows="WIKI_ICON.rows" :palette="WIKI_ICON.palette" style="--u: 3px" />
                </IconTile>
                <IconTile label="Terraverse on GitHub" side="left" @click="bridge.send('open', { url: REPO })">
                    <svg viewBox="0 0 16 16" width="23" height="23" aria-hidden="true">
                        <path fill="currentColor" d="M8 1a7 7 0 0 0-2.21 13.64c.35.06.48-.15.48-.34v-1.19c-1.96.42-2.37-.83-2.37-.83-.32-.81-.78-1.03-.78-1.03-.64-.44.05-.43.05-.43.71.05 1.08.73 1.08.73.63 1.07 1.65.76 2.05.58.06-.46.25-.76.45-.93-1.56-.18-3.2-.78-3.2-3.48 0-.77.27-1.4.72-1.9-.07-.18-.31-.9.07-1.87 0 0 .59-.19 1.93.73A6.7 6.7 0 0 1 8 4.45c.59 0 1.18.08 1.73.23 1.34-.92 1.93-.73 1.93-.73.38.97.14 1.69.07 1.87.45.5.72 1.13.72 1.9 0 2.71-1.64 3.3-3.2 3.47.25.22.48.64.48 1.29v1.82c0 .19.13.4.48.34A7 7 0 0 0 8 1Z" />
                    </svg>
                </IconTile>
                <IconTile label="Attributions" side="left" @click="go('attributions')">
                    <PixelIcon :rows="CREDITS_ICON.rows" :palette="CREDITS_ICON.palette" style="--u: 3px" />
                </IconTile>
            </nav>
            <footer>
                <span v-if="update">{{ update.current }} · </span>built on luanti
                <p v-if="update?.available" class="update">
                    <span>»</span> v{{ update.latest }} is out.
                    <template v-if="update.launcher">Choose it in the launcher.</template>
                    <template v-else>Run <code>terraverse update</code></template>
                </p>
            </footer>
        </div>
        <!-- a friend's world asked for before the menu was up: the leaving screen's glass, carried on -->
        <div v-if="pendingJoin.who.value && entering === null" class="joining"><p><Spinner :label="`Joining @${pendingJoin.who.value}`" /> Joining @{{ pendingJoin.who.value }}'s world</p></div>
    </main>
</template>

<style scoped>
/* as App.vue's leaving screen, so leaving a world for a friend's reads as one wait */
.joining { position: fixed; inset: 0; z-index: 4; display: grid; place-items: center; background: rgb(4 7 11 / 0.55); }
.joining p { display: flex; gap: 0.75rem; align-items: center; margin: 0; color: var(--ink); font: 0.95rem var(--font-sans); text-shadow: 0 1px 2px rgb(0 0 0 / 0.6); }
.entering { position: absolute; right: 16px; bottom: 16px; z-index: 1; width: 320px; }
.menu {
    position: relative;
    height: 100%;
    display: grid;
    place-items: center;
    overflow: hidden;
    background: transparent;
}
.menu:has(.home)::before {
    /* behind Home's title only: anywhere else it would take the mouse from
       the planet (the shell gives the page any pixel it draws at all) */
    content: "";
    position: absolute;
    inset: 0;
    pointer-events: none;
    /* faint enough to leave the frame sharp: the engine frosts what's under anything ≥ 20% solid
       (shell/host/gpu_programs.cpp), and the letters clear their own stars (Home's halo) */
    background: radial-gradient(ellipse 30% 46% at 50% 50%, rgb(3 8 15 / 0.18), transparent 100%);
}
.menu > :deep(section), .menu > :deep(.home) { position: relative; z-index: 1; }

.error {
    position: absolute;
    top: 20px;
    z-index: 2;
    display: flex;
    gap: 16px;
    align-items: center;
    padding: 10px 14px;
    border: var(--b) solid var(--edge); border-radius: var(--radius);
    background: var(--danger-lo);
    box-shadow: var(--raised), 6px 6px 0 rgb(0 0 0 / 0.35);
}
.error button { border: 0; background: none; padding: 0 4px; }

.corners { position: absolute; inset: 0; z-index: 1; pointer-events: none; }
.corners > * { pointer-events: auto; }
.tools { position: absolute; right: 20px; bottom: 20px; display: flex; gap: 10px; }
footer .update { margin: 4px 0 0; color: var(--ink); }
footer .update code { font-family: "JetBrains Mono", monospace; text-transform: none; }
footer .update span { color: rgb(0 148 210); }
footer {
    position: absolute;
    left: 20px;
    bottom: 14px;
    font: 11px var(--font-display);
    color: var(--ink-faint);
    text-transform: uppercase;
}

</style>
