<script setup lang="ts">
// The passive tree (sprint 195), in the inventory's look: its frame, its strips, its cells, laid out as a graph as
// the server sends it. A column of branches down the side (each centres the view on its own), the graph beside it,
// and a card at the cursor for the node under it. While `open` is false every node is shown shut: the tree's
// laid out ahead of what it gives. Drag to move about it, the wheel to zoom.
import { computed, ref } from "vue"

type Kind = "start" | "small" | "notable" | "keystone"
type Node = { id: string; kind: Kind; name: string; says: readonly string[]; branch: string; x: number; y: number }
const props = defineProps<{
    nodes: readonly Node[]
    links: readonly (readonly [string, string])[]
    branches: readonly { id: string; name: string }[]
    taken: readonly string[]
    points: number
    level: number
    open: boolean
    /** Each node's lines the game doesn't do yet, by id. */
    soon: Record<string, readonly string[]>
}>()
const emit = defineEmits<{ take: [id: string]; reset: [] }>()

const COLOURS: Record<string, string> = {
    "": "#e8c766", might: "#d8583a", grace: "#5fc46c", arcana: "#4f8ff0", bulwark: "#c9a24a", wilds: "#a070e0",
}
// each kind's cell, in px at full zoom: a passive the hotbar's slot, a notable the craft result's, a keystone more
const CELL: Record<Kind, number> = { start: 56, small: 40, notable: 52, keystone: 60 }
const KIND_NAMES: Record<Kind, string> = { start: "Start", small: "Passive", notable: "Notable", keystone: "Keystone" }
// a pixel mark for each branch, 7×7: the inventory's icons are pixels too
const MARKS: Record<string, string> = {
    "": "M3 0h1v7h-1zM0 3h7v1h-7z",
    might: "M1 0h2v1h-2zM4 0h2v1h-2zM0 1h7v2h-7zM1 3h5v1h-5zM2 4h3v1h-3zM3 5h1v2h-1z",
    grace: "M3 0h1v1h-1zM2 1h3v1h-3zM1 2h5v1h-5zM3 3h1v4h-1zM1 5h1v1h-1zM5 5h1v1h-1z",
    arcana: "M3 0h1v2h-1zM0 3h2v1h-2zM5 3h2v1h-2zM3 5h1v2h-1zM2 2h3v3h-3z",
    bulwark: "M0 0h7v4h-7zM1 4h5v1h-5zM2 5h3v1h-3zM3 6h1v1h-1z",
    wilds: "M3 0h1v1h-1zM2 1h3v1h-3zM1 2h5v2h-5zM0 4h7v1h-7zM3 5h1v2h-1z",
}

const byId = computed(() => new Map(props.nodes.map(n => [n.id, n])))
const takenSet = computed(() => new Set(props.taken))
// what can be taken next: beside one taken, not taken itself (none while the tree's shut)
const reachable = computed(() => {
    const out = new Set<string>()
    if (!props.open) return out
    for (const [a, b] of props.links) {
        if (takenSet.value.has(a) && !takenSet.value.has(b)) out.add(b)
        if (takenSet.value.has(b) && !takenSet.value.has(a)) out.add(a)
    }
    return out
})
const stateOf = (n: Node) => (takenSet.value.has(n.id) ? "taken" : reachable.value.has(n.id) ? "open" : "shut")
const lines = computed(() => props.links.map(([a, b]) => {
    const p = byId.value.get(a)!, q = byId.value.get(b)!
    const state = takenSet.value.has(a) && takenSet.value.has(b) ? "taken" : reachable.value.has(a) || reachable.value.has(b) ? "near" : "far"
    return { key: `${a}-${b}`, x1: p.x, y1: p.y, x2: q.x, y2: q.y, state: state }
}))
const extent = computed(() => props.nodes.reduce((r, n) => Math.max(r, Math.abs(n.x), Math.abs(n.y)), 0) + 80)

// the view: a fixed window (a panel's frame sizes itself to what it holds) onto the plane, moved and scaled
const W = 1200, H = 740
const view = ref({ x: 0, y: 0, zoom: 0.72 })
const plane = computed(() => `translate(${W / 2 - view.value.x * view.value.zoom}px, ${H / 2 - view.value.y * view.value.zoom}px) scale(${view.value.zoom})`)
let drag: { x: number; y: number; vx: number; vy: number; moved: boolean } | null = null
function down(e: PointerEvent): void {
    drag = { x: e.clientX, y: e.clientY, vx: view.value.x, vy: view.value.y, moved: false }
    ;(e.currentTarget as Element).setPointerCapture(e.pointerId)
}
function move(e: PointerEvent): void {
    const field = (e.currentTarget as Element).getBoundingClientRect()
    cursor.value = { x: e.clientX - field.left, y: e.clientY - field.top }
    if (!drag) return
    const dx = e.clientX - drag.x, dy = e.clientY - drag.y
    if (Math.abs(dx) + Math.abs(dy) > 3) drag.moved = true
    view.value = { ...view.value, x: drag.vx - dx / view.value.zoom, y: drag.vy - dy / view.value.zoom }
}
function up(): void {
    setTimeout(() => { drag = null }, 0)
}
function wheel(e: WheelEvent): void {
    const zoom = Math.min(1.6, Math.max(0.35, view.value.zoom * (e.deltaY < 0 ? 1.12 : 1 / 1.12)))
    view.value = { ...view.value, zoom: zoom }
}
/** The view brought to a branch: the middle of its nodes. */
function centre(branch: string): void {
    const own = props.nodes.filter(n => n.branch === branch)
    if (own.length === 0) return
    const x = own.reduce((s, n) => s + n.x, 0) / own.length, y = own.reduce((s, n) => s + n.y, 0) / own.length
    view.value = { x: branch === "" ? 0 : x, y: branch === "" ? 0 : y, zoom: branch === "" ? 0.72 : 1 }
}
function clicked(n: Node): void {
    if (drag?.moved) return
    if (reachable.value.has(n.id)) emit("take", n.id)
}

// the card: at the cursor, kept inside the field
const hover = ref<Node | null>(null)
const cursor = ref({ x: 0, y: 0 })
const CARD_W = 232
const cardAt = computed(() => {
    const x = cursor.value.x + 18 + CARD_W > W ? cursor.value.x - 18 - CARD_W : cursor.value.x + 18
    return { left: `${x}px`, top: `${Math.min(cursor.value.y + 14, H - 150)}px` }
})
const branchName = (id: string) => props.branches.find(b => b.id === id)?.name ?? "The start"
const hint = (n: Node): string => {
    if (!props.open) return n.kind === "start" ? "Every path begins here" : "Not in the game yet"
    const s = stateOf(n)
    if (s === "taken") return "Yours"
    if (s === "open") return props.points > 0 ? "Click to take" : "No points left"
    return "Take one beside it first"
}

const counts = computed(() => props.branches.map(b => ({
    ...b, taken: props.taken.filter(id => byId.value.get(id)?.branch === b.id).length,
})))
</script>

<template>
    <div class="frame">
        <!-- the inventory's column of armour slots, here the branches: each centres the view on its own -->
        <nav class="side" aria-label="Branches">
            <button type="button" class="cell pickable" :style="{ '--c': COLOURS[''] }" aria-label="The start" @click="centre('')"
                @mouseenter="hover = byId.get('start') ?? null" @mouseleave="hover = null">
                <svg viewBox="0 0 7 7" shape-rendering="crispEdges" aria-hidden="true"><path :d="MARKS['']" /></svg>
            </button>
            <button v-for="b in counts" :key="b.id" type="button" class="cell pickable branch" :style="{ '--c': COLOURS[b.id] }"
                :aria-label="b.name" :title="b.name" @click="centre(b.id)">
                <svg viewBox="0 0 7 7" shape-rendering="crispEdges" aria-hidden="true"><path :d="MARKS[b.id]" /></svg>
                <span class="count">{{ b.taken }}</span>
            </button>
            <!-- what's yours to spend, at the column's foot: your level, and the points it's given -->
            <div class="cell stat first" :title="`Level ${level}`" @mouseenter="hover = null">
                <span class="label">LV</span><b>{{ level }}</b>
            </div>
            <div class="cell stat" :class="{ lit: points > 0 }" :title="`${points} passive point${points === 1 ? '' : 's'} to spend`">
                <svg viewBox="0 0 7 7" shape-rendering="crispEdges" aria-hidden="true"><path d="M3 0h1v2h-1zM0 3h2v1h-2zM5 3h2v1h-2zM3 5h1v2h-1zM2 2h3v3h-3z" /></svg>
                <b class="corner">{{ points }}</b>
            </div>
        </nav>
        <div class="main">
            <div class="field strip" :style="{ width: `${W}px`, height: `${H}px` }"
                @pointerdown="down" @pointermove="move" @pointerup="up" @pointerleave="hover = null" @wheel.prevent="wheel">
                <div class="plane" :style="{ transform: plane }">
                    <svg class="links" :style="{ left: `${-extent}px`, top: `${-extent}px` }" :width="extent * 2" :height="extent * 2"
                        :viewBox="`${-extent} ${-extent} ${extent * 2} ${extent * 2}`">
                        <line v-for="l in lines" :key="l.key" :x1="l.x1" :y1="l.y1" :x2="l.x2" :y2="l.y2" :class="['link', l.state]" />
                    </svg>
                    <button v-for="n in nodes" :key="n.id" type="button" :class="['cell', 'node', n.kind, stateOf(n), { hovered: hover?.id === n.id }]"
                        :style="{ left: `${n.x - CELL[n.kind] / 2}px`, top: `${n.y - CELL[n.kind] / 2}px`, width: `${CELL[n.kind]}px`, height: `${CELL[n.kind]}px`, '--c': COLOURS[n.branch] }"
                        :aria-label="n.name" @pointerenter="hover = n" @click="clicked(n)">
                        <svg viewBox="0 0 7 7" shape-rendering="crispEdges" aria-hidden="true"><path :d="MARKS[n.branch]" /></svg>
                    </button>
                </div>
                <div v-if="hover" class="card" :class="hover.kind" :style="{ ...cardAt, width: `${CARD_W}px`, '--c': COLOURS[hover.branch] }">
                    <header>
                        <strong>{{ hover.name }}</strong>
                        <span>{{ KIND_NAMES[hover.kind] }} · {{ branchName(hover.branch) }}</span>
                    </header>
                    <ul>
                        <li v-for="line in hover.says" :key="line" :class="{ soon: soon[hover.id]?.includes(line) }">{{ line }}</li>
                    </ul>
                    <footer>{{ hint(hover) }}</footer>
                </div>
                <span class="hint">Drag to move · wheel to zoom</span>
            </div>
        </div>
    </div>
</template>

<style scoped>
/* the inventory's frame and cells (the game's cell.css): a dark field in one hairline, sections inside it in
   their own, each node one of its cells */
/* one gap everywhere: round the edge, and between the column and the graph */
.frame {
    --gap: 0.4rem;
    display: flex; gap: var(--gap); padding: var(--gap);
    border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(4 7 11 / 0.72);
}
.strip { border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(4 7 11 / 0.72); }
.side { display: flex; flex-direction: column; gap: 0.25rem; flex: none; }
.side .stat.first { margin-top: auto; }
.main { display: flex; flex-direction: column; gap: var(--gap); }

.cell {
    position: relative; display: grid; place-items: center; padding: 0;
    border: 1px solid rgb(231 237 244 / 0.06); border-radius: var(--radius);
    background: rgb(231 237 244 / 0.025); color: rgb(231 237 244 / 0.16);
}
.side .cell { width: 2.75rem; height: 2.75rem; color: var(--c); }
.cell svg { width: 45%; height: 45%; }
.cell path { fill: currentColor; }
.pickable { cursor: pointer; }
.pickable:hover { border-color: var(--edge-lit, rgb(231 237 244 / 0.3)); background: rgb(231 237 244 / 0.05); }
.count { position: absolute; right: 0.15rem; bottom: 0.05rem; color: var(--ink-faint); font: 0.5rem var(--font-display); }

.field { position: relative; overflow: hidden; cursor: grab; user-select: none; touch-action: none; }
.field:active { cursor: grabbing; }
.plane { position: absolute; left: 0; top: 0; width: 0; height: 0; transform-origin: 0 0; }
.links { position: absolute; overflow: visible; pointer-events: none; }
.link { stroke-width: 2; }
.link.far { stroke: rgb(231 237 244 / 0.08); }
.link.near { stroke: rgb(231 237 244 / 0.22); }
.link.taken { stroke: #e8c766; stroke-width: 3; }

.node { position: absolute; background: rgb(9 13 19); }
.node.notable { border-color: rgb(231 237 244 / 0.14); }
.node.keystone { border-width: 2px; border-color: rgb(231 237 244 / 0.18); }
.node.notable svg, .node.keystone svg { color: rgb(231 237 244 / 0.24); }
.node.hovered { border-color: var(--edge-lit, rgb(231 237 244 / 0.35)); background: rgb(20 26 34); color: var(--c); }
.node.open { cursor: pointer; border-color: var(--edge-lit, rgb(231 237 244 / 0.3)); color: var(--c); }
.node.open:hover { border-color: var(--c); }
.node.taken { border-color: var(--c); background: var(--glass-lit, rgb(20 40 70)); color: var(--c); box-shadow: 0 0 10px -2px var(--c); }
.node.start { border-color: #e8c766; color: #e8c766; }

/* the card: the game's tooltip grown a header and a footer, its edge the node's branch */
.card {
    position: absolute; z-index: 2; display: grid; gap: 0.4rem; padding: 0.55rem 0.7rem; pointer-events: none;
    border: 1px solid var(--glass-edge); border-top: 1px solid var(--c); border-radius: var(--radius);
    background: var(--glass-strong, rgb(8 12 18 / 0.95)); box-shadow: 0 6px 18px rgb(0 0 0 / 0.45);
}
.card header { display: grid; gap: 0.15rem; }
.card strong { color: var(--c); font: 0.8rem var(--font-display); letter-spacing: 0.04em; }
.card header span { color: var(--ink-faint); font: 0.55rem var(--font-display); text-transform: uppercase; letter-spacing: 0.1em; }
.card ul { display: grid; gap: 0.15rem; margin: 0; padding: 0; list-style: none; }
.card li { color: var(--ink); font: 0.75rem var(--font); }
/* a line the game doesn't do yet: shown, faint, saying so */
.card li.soon { color: var(--ink-faint); }
.card li.soon::after { content: " (soon)"; font-style: italic; }
.card li::before { content: "»"; margin-right: 0.35rem; color: var(--accent-hi, #7fb2ff); }
.card footer { padding-top: 0.35rem; border-top: 1px solid var(--glass-edge); color: var(--ink-faint); font: italic 0.65rem var(--font); }
.card.keystone strong { font-size: 0.9rem; }

.hint { position: absolute; left: 0.5rem; bottom: 0.35rem; color: var(--ink-faint); font: 0.55rem var(--font); pointer-events: none; }
.stat { color: var(--ink-faint); }
.stat .label { position: absolute; left: 0.2rem; top: 0.1rem; font: 0.45rem var(--font-display); letter-spacing: 0.08em; }
.stat b { color: var(--ink); font: 0.8rem var(--font-display); font-weight: normal; }
.stat b.corner { position: absolute; right: 0.2rem; bottom: 0.05rem; font-size: 0.6rem; }
.stat.lit { border-color: var(--edge-lit-hi, #7fb2ff); color: var(--accent-hi, #7fb2ff); }
</style>
