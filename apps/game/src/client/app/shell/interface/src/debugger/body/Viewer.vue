<script setup lang="ts">
/**
 * The viewer: the engine draws the move playing natively in the box this leaves (bridge/motion_preview.h), under
 * the page. Drag to go round it, the wheel to come closer. Over it, floating: on the left whether it plays and how
 * fast (a stride's pace too), on the right what of it's drawn, and the one active in game as a ghost behind it.
 */
import { computed, onBeforeUnmount, onMounted, ref } from "vue"
import type { MotionRole, PreviewInspector, PreviewOrbit } from "../../bridge/index.ts"
import { sceneRect } from "../../wiki/sceneRect.ts"
import type { BodyStoreHandle } from "./store.ts"

const props = defineProps<{ body: BodyStoreHandle; role: MotionRole | null; seen: string | null; preview: PreviewInspector | null; compare: boolean }>()
const emit = defineEmits<{ compare: [on: boolean]; act: [done: Promise<unknown>] }>()
const box = ref<HTMLElement | null>(null)
const playing = computed(() => props.role?.variants.find((v) => v.id === props.seen) ?? null)
const cycle = computed(() => props.role?.kind === "cycle")
const pace = computed(() => (props.preview && props.preview.pace >= 0 ? props.preview.pace : playing.value?.pace ?? 1))
const number = (e: Event) => Number((e.target as HTMLInputElement).value)

// where the engine draws: told whenever the box moves or grows, and that it's gone when this is
const fail = (e: unknown) => console.error("body viewer", e)
const sizes = new ResizeObserver(() => void props.body.place(sceneRect(box.value)).catch(fail))
onMounted(() => box.value && sizes.observe(box.value))
onBeforeUnmount(() => {
    sizes.disconnect()
    void props.body.place(null).catch(fail)
})

// Orbiting: from where the engine last said it was, by how far the mouse has gone since it was pressed
const TURN = 0.01 // radians a pixel
let from: { x: number; y: number; orbit: PreviewOrbit } | null = null
const orbit = (o: PreviewOrbit) => emit("act", props.body.orbit(o))
const press = (e: PointerEvent) => {
    if (!props.preview || (e.target as HTMLElement).closest(".controls")) return
    from = { x: e.clientX, y: e.clientY, orbit: props.preview.orbit }
    ;(e.currentTarget as HTMLElement).setPointerCapture(e.pointerId)
}
const drag = (e: PointerEvent) => {
    if (!from) return
    const pitch = Math.min(1.4, Math.max(-1.4, from.orbit.pitch + (e.clientY - from.y) * TURN))
    orbit({ yaw: from.orbit.yaw + (e.clientX - from.x) * TURN, pitch: pitch, zoom: from.orbit.zoom })
}
const lift = () => (from = null)
const wheel = (e: WheelEvent) => {
    const o = props.preview?.orbit
    if (o) orbit({ yaw: o.yaw, pitch: o.pitch, zoom: Math.min(4, Math.max(0.2, o.zoom * Math.exp(e.deltaY * 0.001))) })
}
const shows = (body: boolean, skeleton: boolean) => emit("act", props.body.shows({ body: body, skeleton: skeleton }))
</script>

<template>
    <section ref="box" class="viewer" @pointerdown="press" @pointermove="drag" @pointerup="lift" @pointercancel="lift" @wheel.prevent="wheel">
        <p v-if="!role" class="empty">Pick a move below to play it here.</p>
        <template v-if="role && preview">
            <div class="controls left">
                <button class="play" :title="preview.held ? 'Play' : 'Hold'" @click="emit('act', body.hold(!preview.held))">{{ preview.held ? "▶" : "❚❚" }}</button>
                <label title="How fast it plays: 1 as recorded">
                    <span>speed</span>
                    <input type="range" min="0.05" max="1" step="0.05" :value="preview.speed" @input="(e) => emit('act', body.speed(number(e)))" />
                    <span class="num">×{{ preview.speed.toFixed(2) }}</span>
                </label>
                <label v-if="cycle" title="How fast it goes, legs a second (double-click: its own)" @dblclick="emit('act', body.pace(-1))">
                    <span>pace</span>
                    <input type="range" min="0.3" max="7" step="0.05" :value="pace" @input="(e) => emit('act', body.pace(number(e)))" />
                    <span class="num">{{ pace.toFixed(2) }}</span>
                </label>
            </div>
            <div class="controls right">
                <button :class="{ on: preview.body }" @click="shows(!preview.body || !preview.skeleton, preview.skeleton)">Body</button>
                <button :class="{ on: preview.skeleton }" @click="shows(preview.body, !preview.skeleton || !preview.body)">Skeleton</button>
                <button :class="{ on: compare }" :disabled="role.chosen === seen"
                    :title="role.chosen === seen ? 'This is the one active in game' : `${role.chosen} (active in game) as a ghost behind it`"
                    @click="emit('compare', !compare)">Ghost</button>
            </div>
        </template>
    </section>
</template>

<style scoped>
.viewer { position: relative; min-width: 0; aspect-ratio: 16 / 10; max-height: 60cqh; cursor: grab; touch-action: none;
    /* as near see-through as can be, but not quite: the engine gives the page the mouse only where it's painted (host/input.cpp) */
    background: rgb(0 0 0 / 0.01); }
.viewer:active { cursor: grabbing; }
.empty { position: absolute; inset: 0; display: grid; place-items: center; margin: 0; font-size: 12px; color: var(--dt-dim); }
/* floating straight over the figure: no card, each control its own glass */
.controls { position: absolute; bottom: 8px; display: flex; flex-direction: column; gap: 4px; cursor: default; }
.left { left: 8px; align-items: flex-start; }
.right { right: 8px; align-items: stretch; }
label { display: flex; align-items: center; gap: 6px; font-size: 10px; color: var(--dt-dim); text-shadow: 0 1px 2px #000; }
label > span:first-child { width: 34px; }
input { width: 96px; accent-color: var(--dt-accent); }
.num { font-family: var(--mono, monospace); color: var(--dt-ink); width: 34px; }
button { border: 1px solid var(--dt-chip-line); background: var(--dt-bg); color: var(--dt-dim); font: inherit; font-size: 11px;
    padding: 2px 8px; white-space: nowrap; border-radius: var(--radius); cursor: default; }
button:hover:not(:disabled) { color: var(--dt-ink); }
button.on { color: var(--dt-ink); border-color: var(--dt-accent); background: var(--dt-held); }
button:disabled { color: var(--dt-faint); }
.play { width: 28px; padding: 2px 0; }
</style>
