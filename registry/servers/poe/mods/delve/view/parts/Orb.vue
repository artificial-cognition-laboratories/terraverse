<script setup lang="ts">
// An orb (sprint 195): a glass sphere in an iron rim, the liquid in it as full as `value` of `max`, drawn in pixels
// on a 36 grid as the game's own art is. Life's is blood, mana's the deep ocean. When the value moves, the liquid
// eases to it for a moment; it's still otherwise (the page repaints whatever animates).
import { computed, onBeforeUnmount, ref, watch } from "vue"

const props = defineProps<{ value: number; max: number; tone: "life" | "mana"; label: string }>()

const N = 36
const C = (N - 1) / 2
const GLASS = 13.2 // radius of the glass inside the rim
const RIM = 17.6

const TONES = {
    life: { deep: "#2a050b", low: "#5c0c18", mid: "#9b1527", high: "#d22c41", surface: "#ff7a86", glow: "rgb(210 44 65 / 0.35)" },
    mana: { deep: "#04112c", low: "#0a2a63", mid: "#164f9f", high: "#2f84dc", surface: "#9ad6ff", glow: "rgb(47 132 220 / 0.35)" },
} as const
const IRON = { dark: "#121318", mid: "#262a33", light: "#3e4450", edge: "#5b6270" }
const BRONZE = { dark: "#5a4523", light: "#a8864a" }
const GLASS_EMPTY = { deep: "#05070c", mid: "#0b0f18", sheen: "#1a2130" }

// the share shown, eased toward the share it is
const shown = ref(share())
let frame = 0
function share(): number {
    return props.max > 0 ? Math.min(1, Math.max(0, props.value / props.max)) : 0
}
watch(() => [props.value, props.max], () => {
    cancelAnimationFrame(frame)
    const from = shown.value, to = share(), start = performance.now()
    const step = (now: number) => {
        const t = Math.min(1, (now - start) / 320)
        shown.value = from + (to - from) * (1 - Math.pow(1 - t, 3))
        if (t < 1) frame = requestAnimationFrame(step)
    }
    frame = requestAnimationFrame(step)
})
onBeforeUnmount(() => cancelAnimationFrame(frame))

/** Each pixel's colour, or null for none; merged into runs along each row. */
const runs = computed(() => {
    const t = TONES[props.tone]
    // the liquid's top row: full is the glass's top, empty its bottom
    const top = C + GLASS - shown.value * (2 * GLASS)
    const out: { x: number; y: number; w: number; c: string }[] = []
    for (let y = 0; y < N; y++) {
        let run: { x: number; c: string } | null = null
        const flush = (x: number) => { if (run) out.push({ x: run.x, y: y, w: x - run.x, c: run.c }); run = null }
        for (let x = 0; x <= N; x++) {
            const c = x < N ? pixel(x, y, top, t) : null
            if (run && c === run.c) continue
            flush(x)
            if (c) run = { x: x, c: c }
        }
    }
    return out
})

function pixel(x: number, y: number, top: number, t: (typeof TONES)[keyof typeof TONES]): string | null {
    const dx = x - C, dy = y - C
    const d = Math.hypot(dx, dy)
    if (d > RIM) return null
    if (d > GLASS) {
        // the rim: iron lit from the top left, eight bronze studs round it
        const a = Math.atan2(dy, dx)
        const stud = Math.abs(((a / (Math.PI / 4)) % 1 + 1) % 1 - 0.5) < 0.09 && d > GLASS + 1.2 && d < RIM - 1.2
        if (stud) return dx + dy < 0 ? BRONZE.light : BRONZE.dark
        if (d > RIM - 0.9) return IRON.dark
        if (d < GLASS + 0.9) return IRON.dark
        const lit = -(dx + dy) / (Math.SQRT2 * d)
        return lit > 0.45 ? IRON.edge : lit > 0 ? IRON.light : lit > -0.5 ? IRON.mid : IRON.dark
    }
    // a glint on the glass, top left, over whatever's behind it
    const gx = x - (C - 5), gy = y - (C - 6)
    if (gx * gx * 0.8 + gy * gy * 1.6 < 5) return gx + gy < -1 ? "#ffffff" : "#d8e4f0"
    const edge = d / GLASS
    if (y < Math.floor(top)) return edge > 0.85 ? GLASS_EMPTY.deep : (dx + dy < -6 ? GLASS_EMPTY.sheen : GLASS_EMPTY.mid)
    if (y === Math.floor(top)) return t.surface
    // the liquid: brightest high and toward the light, darkest at the bottom and the edge
    const depth = (y - top) / (2 * GLASS)
    const shade = edge * 0.6 + depth * 0.5 + (dx + dy > 0 ? 0.12 : -0.08)
    return shade < 0.32 ? t.high : shade < 0.58 ? t.mid : shade < 0.8 ? t.low : t.deep
}
</script>

<template>
    <div class="orb" :class="tone">
        <svg :viewBox="`0 0 ${N} ${N}`" shape-rendering="crispEdges" aria-hidden="true">
            <rect v-for="(r, i) in runs" :key="i" :x="r.x" :y="r.y" :width="r.w" height="1" :fill="r.c" />
        </svg>
        <div class="reading">
            <span class="value">{{ Math.ceil(value) }}</span>
            <span class="max">/ {{ max }}</span>
        </div>
        <span class="label">{{ label }}</span>
    </div>
</template>

<style scoped>
.orb { position: relative; display: grid; justify-items: center; width: 9rem; }
svg { width: 9rem; height: 9rem; image-rendering: pixelated; filter: drop-shadow(0 0.3rem 0.6rem rgb(0 0 0 / 0.6)); }
.life svg { filter: drop-shadow(0 0 1.2rem rgb(210 44 65 / 0.25)) drop-shadow(0 0.3rem 0.6rem rgb(0 0 0 / 0.6)); }
.mana svg { filter: drop-shadow(0 0 1.2rem rgb(47 132 220 / 0.25)) drop-shadow(0 0.3rem 0.6rem rgb(0 0 0 / 0.6)); }
.reading {
    position: absolute; top: 3.7rem; display: flex; align-items: baseline; gap: 0.2rem;
    color: #fff; text-shadow: 0 1px 0 #000, 0 0 4px #000;
}
.value { font: 1.15rem var(--font-display); }
.max { font: 0.7rem var(--font-display); opacity: 0.75; }
.label {
    margin-top: -0.2rem; color: var(--ink-faint); font: 0.6rem var(--font-display);
    letter-spacing: 0.15em; text-transform: uppercase; text-shadow: 0 1px 0 #000;
}
</style>
