<script setup lang="ts">
/**
 * What's over a film's picture (sprint 207: client/app/film/overlay.h), in place of the game's HUD while a shot has the
 * camera: each piece as it is at the moment the engine says. Filmed, the page is painted when Chromium's ready, not
 * when it's asked; so once everything here is drawn for frame `n`, a mark in the corner says so in its colour, and
 * the engine keeps the frame only then (and puts back what the mark covered).
 */
import { nextTick, ref, watch } from "vue"
import type { FilmOver, FilmState } from "../bridge"
import ModFrame from "../game/mods/ModFrame.vue"
import StockPiece from "./StockPiece.vue"

const props = defineProps<{ film: FilmState }>()
/** The frame everything's drawn for. */
const drawn = ref(-1)
/** Which frame each mod's piece last said it had drawn, by its key: they draw in frames of their own. */
const theirs = new Map<string, number>()
const own = (o: FilmOver) => o.piece.startsWith("ui:")

function mark(n: number): string {
    const four = (at: number) => ((n >> at) & 15) * 17
    return `rgb(${four(0)} ${four(4)} ${four(8)})`
}

async function settle(): Promise<void> {
    const { n, marking, over } = props.film
    if (!marking) return
    if (over.some(o => !own(o) && theirs.get(o.key) !== n)) return
    await nextTick()
    await document.fonts.ready
    // (a mod's frame can be composited one behind the page that holds it)
    if (over.some(o => !own(o))) for (let i = 0; i < 2; i++) await new Promise(requestAnimationFrame)
    if (props.film.n === n) drawn.value = n
}
function painted(key: string, n: number): void {
    theirs.set(key, n)
    void settle()
}
watch(() => props.film, film => {
    for (const key of theirs.keys()) if (!film.over.some(o => o.key === key)) theirs.delete(key)
    void settle()
}, { immediate: true })

/** Pinned, it stands over its point; out of sight, it's away. */
function placed(o: FilmOver) {
    if (!o.pin) return undefined
    return { left: `${(o.pin.x * 100).toFixed(4)}vw`, top: `${(o.pin.y * 100).toFixed(4)}vh`, visibility: o.pin.seen ? "visible" as const : "hidden" as const }
}
</script>

<template>
    <div class="film">
        <div v-for="o in film.over" :key="o.key" :class="{ pinned: o.pin }" :style="placed(o)">
            <StockPiece v-if="own(o)" :over="o" />
            <ModFrame
                v-else
                :piece="{ mod: o.piece.split(':')[0]!, id: o.key, as: o.piece, at: 'top', props: o.props }"
                :moment="{ n: film.n, t: o.t, seconds: o.seconds }"
                :whole="!o.pin"
                @painted="painted(o.key, $event)"
            />
        </div>
        <i v-if="film.marking" class="mark" :style="{ background: mark(drawn) }" />
    </div>
</template>

<style scoped>
.film { position: fixed; inset: 0; overflow: hidden; pointer-events: none; }
.pinned { position: fixed; transform: translate(-50%, -100%); }
.mark { position: fixed; left: 0; top: 0; width: calc(100vh / 90); height: calc(100vh / 90); }
</style>
