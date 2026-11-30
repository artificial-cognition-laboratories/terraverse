<script setup lang="ts">
import { computed, nextTick, onMounted, onUnmounted, ref, watch } from "vue"
import type { DockSide, LogLine } from "../bridge/index.ts"
import type { TableFeedHandle } from "../table/types.ts"
import ConsoleTab from "./console/ConsoleTab.vue"
import MemoryTab from "./memory/MemoryTab.vue"
import type { MemoryStoreHandle } from "./memory/store.ts"
import PerfTab from "./perf/PerfTab.vue"
import type { PerfStoreHandle } from "./perf/store.ts"
import NetworkTab from "./net/NetworkTab.vue"
import type { NetStoreHandle } from "./net/store.ts"
import ServerTab from "./server/ServerTab.vue"
import type { ServerStoreHandle } from "./server/store.ts"
import WorldTab from "./world/WorldTab.vue"
import type { WorldStoreHandle } from "./world/store.ts"
import BodyTab from "./body/BodyTab.vue"
import type { BodyStoreHandle } from "./body/store.ts"
import Menu, { type MenuItem } from "./Menu.vue"
import { TABS, type TabId } from "./tabs.ts"

/**
 * The debugger, filling its page beside the game. A tool rather than part of
 * the game, so it dresses as a browser's devtools do, not in the game's kit:
 * a dark rail of labelled tabs, those that don't fit folded behind », and its
 * own buttons at the end.
 */
const props = defineProps<{ side: DockSide; log: TableFeedHandle<LogLine>; perf: PerfStoreHandle; net: NetStoreHandle; server: ServerStoreHandle; world: WorldStoreHandle; body: BodyStoreHandle; memory: MemoryStoreHandle; exportTrace: () => Promise<string> }>()
const emit = defineEmits<{ dock: [side: DockSide]; tab: [id: TabId]; grab: []; close: [] }>()
const tab = ref<TabId>(TABS[0].id)
// the engine describes what a tab inspects only while it shows
watch(tab, (id) => emit("tab", id), { immediate: true })
const shown = computed(() => TABS.find((t) => t.id === tab.value) ?? TABS[0])

// Which tabs fit: every tab's width is measured once, laid out in full, then
// the rail keeps as many as its width allows, the chosen one always among them.
const rail = ref<HTMLElement | null>(null)
const widths = ref<Map<TabId, number> | null>(null)
const room = ref(0)
const FOLD = 32 // the » button
const fits = computed<TabId[]>(() => {
    const w = widths.value
    const all = TABS.map((t) => t.id)
    if (!w) return all
    const width = (id: TabId) => {
        const px = w.get(id)
        if (px === undefined) throw new Error(`debugger: tab '${id}' was never measured`)
        return px
    }
    if (all.reduce((sum, id) => sum + width(id), 0) <= room.value) return all
    const kept = new Set<TabId>([tab.value])
    let used = width(tab.value)
    for (const id of all) {
        if (kept.has(id)) continue
        if (used + width(id) > room.value - FOLD) break
        kept.add(id)
        used += width(id)
    }
    return all.filter((id) => kept.has(id))
})
const folded = computed(() => TABS.filter((t) => !fits.value.includes(t.id)))

let watcher: ResizeObserver | null = null
onMounted(async () => {
    await document.fonts.ready
    await nextTick()
    const el = rail.value
    if (!el) throw new Error("debugger: the tab rail isn't mounted")
    const buttons = Array.from(el.querySelectorAll<HTMLElement>("[role=tab]"))
    widths.value = new Map(TABS.map((t, i) => {
        const button = buttons[i]
        if (!button) throw new Error(`debugger: no button for tab '${t.id}'`)
        return [t.id, button.offsetWidth]
    }))
    watcher = new ResizeObserver(() => (room.value = el.clientWidth))
    watcher.observe(el)
    room.value = el.clientWidth
})
onUnmounted(() => watcher?.disconnect())

const open = ref<"fold" | "more" | null>(null)
const toggle = (menu: "fold" | "more") => (open.value = open.value === menu ? null : menu)

const DOCK_BOTTOM = "M1.5 2.5h13v11h-13zM1.5 9.5h13"
const DOCK_RIGHT = "M1.5 2.5h13v11h-13zM10 2.5v11"
type More = "bottom" | "right" | "close"
const more = computed<MenuItem<More>[]>(() => [
    { id: "bottom", label: "Dock to Bottom", icon: DOCK_BOTTOM, checked: props.side === "bottom" },
    { id: "right", label: "Dock to Right", icon: DOCK_RIGHT, checked: props.side === "right" },
    { rule: true },
    { id: "close", label: "Close", shortcut: "F3" },
])
function pickMore(id: More) {
    open.value = null
    if (id === "close") emit("close")
    else if (id !== props.side) emit("dock", id)
}
function pickFolded(id: TabId) {
    open.value = null
    tab.value = id
}
</script>

<template>
    <div class="devtools" :class="[side, { 'see-through': tab === 'body' }]">
        <div class="edge" role="separator" :aria-orientation="side === 'right' ? 'vertical' : 'horizontal'"
            @pointerdown.left.prevent="emit('grab')" />
        <div class="pane">
            <header>
                <nav ref="rail" role="tablist" aria-label="Debugger">
                    <template v-for="t in TABS" :key="t.id">
                        <button v-if="fits.includes(t.id)" role="tab" :aria-selected="t.id === tab" :class="{ on: t.id === tab }"
                            @click="tab = t.id">
                            <svg viewBox="0 0 16 16" aria-hidden="true"><path :d="t.icon" /></svg>
                            <span>{{ t.label }}</span>
                        </button>
                    </template>
                    <div v-if="folded.length" class="hang">
                        <button class="tool dt-opener" :class="{ held: open === 'fold' }" title="More tabs" aria-label="More tabs"
                            @click="toggle('fold')">
                            <svg viewBox="0 0 16 16" aria-hidden="true"><path d="M3.5 4l4 4-4 4M8.5 4l4 4-4 4" /></svg>
                        </button>
                        <Menu v-if="open === 'fold'" class="left" :items="folded.map((t) => ({ id: t.id, label: t.label, icon: t.icon }))"
                            @pick="pickFolded" @close="open = null" />
                    </div>
                </nav>
                <div class="tools">
                    <button class="tool" :title="side === 'right' ? 'Dock to Bottom' : 'Dock to Right'"
                        :aria-label="side === 'right' ? 'Dock to Bottom' : 'Dock to Right'"
                        @click="emit('dock', side === 'right' ? 'bottom' : 'right')">
                        <svg viewBox="0 0 16 16" aria-hidden="true"><path :d="side === 'right' ? DOCK_BOTTOM : DOCK_RIGHT" /></svg>
                    </button>
                    <div class="hang">
                        <button class="tool dt-opener" :class="{ held: open === 'more' }" title="Customize" aria-label="Customize"
                            @click="toggle('more')">
                            <svg viewBox="0 0 16 16" aria-hidden="true" class="dots"><path d="M3 8h.01M8 8h.01M13 8h.01" /></svg>
                        </button>
                        <Menu v-if="open === 'more'" :items="more" checks @pick="pickMore" @close="open = null" />
                    </div>
                    <button class="tool" title="Close (F3)" aria-label="Close" @click="emit('close')">
                        <svg viewBox="0 0 16 16" aria-hidden="true"><path d="M4 4l8 8M12 4l-8 8" /></svg>
                    </button>
                </div>
            </header>
            <main>
                <ConsoleTab v-if="tab === 'console'" :feed="log" />
                <PerfTab v-else-if="tab === 'perf'" :perf="perf" :export-trace="exportTrace" />
                <MemoryTab v-else-if="tab === 'memory'" :memory="memory" :server="server" />
                <NetworkTab v-else-if="tab === 'net'" :perf="perf" :net="net" />
                <ServerTab v-else-if="tab === 'server'" :frames="perf.frames.value" :server="server" />
                <WorldTab v-else-if="tab === 'world'" :world="world" />
                <BodyTab v-else-if="tab === 'body'" :body="body" />
                <div v-else class="empty">
                    <svg viewBox="0 0 16 16" aria-hidden="true"><path :d="shown.icon" /></svg>
                    <h2>{{ shown.label }}</h2>
                    <p>{{ shown.about }}</p>
                    <p class="unwired">Not wired yet: nothing reaches this tab from the engine.</p>
                </div>
            </main>
        </div>
    </div>
</template>

<style scoped>
/*
 * The game's night as glass. The page is see-through: under it the engine draws the night and,
 * from the edge it's docked to, a glow of the game's colours fading in (shell/host/edge_glow.h).
 * Everything the tabs use is a --dt-* name, so they follow this block alone.
 */
.devtools {
    /* the hotbar's two shades (game/cell.css): the strip, dark, and a cell, lifted on it */
    --dt-bg: rgb(4 7 11 / 0.72);           /* the panel: the strip's glass, the game's colour through it */
    --dt-lift: rgb(231 237 244 / 0.035);   /* content: a cell's lift on the strip */
    --dt-rail: rgb(4 7 11 / 0.45);         /* bars and side columns: back down to the strip's dark */
    --dt-solid: var(--night-0);            /* what must hide what scrolls under it: sticky heads */
    --dt-hover: rgb(231 237 244 / 0.05);
    --dt-held: var(--glass-lit);
    --dt-line: rgb(231 237 244 / 0.06); /* quieter than --glass-edge: a tool read for hours */
    --dt-ink: rgb(231 237 244 / 0.84);
    --dt-dim: rgb(231 237 244 / 0.56);
    --dt-faint: rgb(231 237 244 / 0.34);
    --dt-accent: var(--accent-hi);
    --dt-menu: var(--night-1);             /* menus and tips float over content: solid */
    --dt-menu-line: var(--night-3);
    --dt-menu-hover: var(--night-2);
    --dt-row-line: rgb(231 237 244 / 0.025);
    --dt-chip: var(--night-2);
    --dt-chip-line: var(--night-3);
    --dt-error: #d98680;
    --dt-error-bg: rgb(110 31 27 / 0.22);
    --dt-warn: #c9a25e;
    --dt-warn-bg: rgb(92 68 16 / 0.22);
    --dt-action: #84a9d2; /* the accent, quieted: lines it marks are many */

    display: flex; height: 100%; min-width: 0; min-height: 0;
    background: var(--dt-bg); color: var(--dt-ink);
    font: 12px/1.45 var(--font);
    user-select: none;
}
.bottom { flex-direction: column; }
/* the Body tab's viewer is the engine's, drawn under the page: the page leaves it a window, painting its glass itself */
.devtools.see-through { background: transparent; }
.see-through header { background: var(--dt-bg); }
.see-through main { background: transparent; }
.pane { flex: 1; display: flex; flex-direction: column; min-width: 0; min-height: 0; }

/* The edge to the game: a hairline, lit while held, with a wider grip than it shows. */
.edge { flex: none; position: relative; z-index: 2; background: var(--dt-line); }
.right .edge { width: 1px; cursor: col-resize; }
.bottom .edge { height: 1px; cursor: row-resize; }
.edge::after { content: ""; position: absolute; inset: -3px; }
.edge:hover, .edge:active { background: var(--dt-accent); }

header { display: flex; align-items: stretch; height: 34px; flex: none; background: transparent; border-bottom: 1px solid var(--dt-line); box-shadow: var(--sheen); }
nav { display: flex; flex: 1; min-width: 0; }
button { display: flex; align-items: center; border: 0; background: none; color: var(--dt-dim); font: inherit; cursor: default; }

[role=tab] { position: relative; flex: none; gap: 6px; padding: 0 12px 0 10px; white-space: nowrap; font: 0.58rem var(--font-display); text-transform: uppercase; letter-spacing: 0.04em; }
[role=tab]:hover { color: var(--dt-ink); background: var(--dt-hover); }
/* the chosen tab wears the brand's ocean, lit along its foot */
[role=tab].on { color: var(--accent-hi); background: var(--glass-lit); box-shadow: inset 0 -1px 0 var(--edge-lit-hi); }
[role=tab].on svg { stroke: var(--accent-hi); }

.hang { position: relative; display: flex; align-items: center; padding: 0 2px; }
.tools { display: flex; flex: none; align-items: center; gap: 2px; padding: 0 4px; }
.tools > .tool:first-child { margin-left: 4px; }
.tools::before { content: ""; width: 1px; height: 18px; margin-right: 4px; background: var(--dt-line); }
.tool { justify-content: center; width: 28px; height: 28px; border-radius: var(--radius); }
.tool:hover { color: var(--dt-ink); background: var(--dt-hover); }
.tool.held { color: var(--dt-ink); background: var(--dt-held); }
.left { right: auto; left: 0; }

svg { width: 16px; height: 16px; flex: none; fill: none; stroke: currentColor; stroke-width: 1.3; stroke-linecap: round; stroke-linejoin: round; }
.dots { stroke-width: 2.6; }

main { flex: 1; min-height: 0; overflow: auto; background: var(--dt-lift); }
main:has(.console, .perf, .memory, .network, .server) { overflow: hidden; }
.empty { display: flex; flex-direction: column; align-items: center; gap: 6px; max-width: 380px; margin: 0 auto; padding: 48px 20px; text-align: center; }
.empty svg { width: 28px; height: 28px; stroke: var(--dt-faint); stroke-width: 1; }
h2 { margin: 4px 0 0; font-size: 14px; font-weight: 600; }
p { margin: 0; color: var(--dt-dim); }
.unwired { margin-top: 6px; color: var(--dt-faint); font-style: italic; }

/* Its scrollbars too: thin and quiet, not the game's bevelled blocks. */
.devtools :deep(::-webkit-scrollbar) { width: 10px; height: 10px; }
.devtools :deep(::-webkit-scrollbar-track) { background: transparent; box-shadow: none; }
.devtools :deep(::-webkit-scrollbar-thumb) { background: var(--night-4); background-clip: padding-box; border: 2px solid transparent; border-radius: var(--radius); box-shadow: none; }
.devtools :deep(::-webkit-scrollbar-thumb:hover) { background-color: var(--glass-edge-hi); }
</style>
