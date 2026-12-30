<script setup lang="ts">
/**
 * The game's own pieces for over a film's picture: a title, a caption, a label pinned to something, and the end card.
 * Sized by the picture's height, so it's the same at any size, and drawn as it is at its moment (`time.ts`).
 */
import { computed } from "vue"
import type { FilmOver } from "../bridge"
import { time } from "./time.ts"

const props = defineProps<{ over: FilmOver }>()
const text = (v: unknown) => (typeof v === "string" ? v : "")
const say = computed(() => ({ text: text(props.over.props.text), sub: text(props.over.props.sub), low: props.over.props.place === "low" }))
const out = computed(() => time.fall(props.over.t, props.over.seconds))
/** A line of it: up a little into place as it comes, `after` s behind the first. */
function line(after: number) {
    const in_ = time.rise(props.over.t, 0.9, after)
    return { opacity: String(in_ * out.value), transform: `translateY(${((1 - in_) * 1.6).toFixed(3)}vh)` }
}
const rule = computed(() => ({ opacity: String(out.value), transform: `scaleX(${time.rise(props.over.t, 1.1, 0.15).toFixed(4)})` }))
</script>

<template>
    <div v-if="over.piece === 'ui:title'" class="title" :class="{ low: say.low }">
        <h1 :style="line(0)">{{ say.text }}</h1>
        <p v-if="say.sub" :style="line(0.35)">{{ say.sub }}</p>
    </div>
    <div v-else-if="over.piece === 'ui:caption'" class="caption">
        <i :style="rule" />
        <p :style="line(0.1)">{{ say.text }}</p>
        <small v-if="say.sub" :style="line(0.3)">{{ say.sub }}</small>
    </div>
    <div v-else-if="over.piece === 'ui:label'" class="label" :style="{ opacity: String(time.rise(over.t, 0.4) * out) }">
        <p>{{ say.text }}</p>
        <small v-if="say.sub">{{ say.sub }}</small>
        <i :style="{ transform: `scaleY(${time.rise(over.t, 0.5).toFixed(4)})` }" />
    </div>
    <div v-else-if="over.piece === 'ui:end'" class="end" :style="{ backgroundColor: `rgb(4 7 11 / ${(0.62 * time.rise(over.t, 1.2) * out).toFixed(4)})` }">
        <h1 :style="line(0.3)">{{ say.text }}</h1>
        <p v-if="say.sub" :style="line(0.7)">{{ say.sub }}</p>
    </div>
</template>

<style scoped>
h1, p { margin: 0; }
small { display: block; }
.title, .end { position: fixed; inset: 0; display: grid; place-content: center; justify-items: center; gap: 2.2vh; text-align: center; }
.title.low { place-content: end center; padding-bottom: 13vh; }
h1 { color: #fff; font: 400 10vh/1 var(--font-display); letter-spacing: -0.02em; text-shadow: 0 0.3vh 1.6vh rgb(0 0 0 / 0.45); }
.title p, .end p { color: rgb(255 255 255 / 0.92); font: 400 2.9vh/1.4 var(--font-sans); letter-spacing: 0.01em; text-shadow: 0 0.1vh 0.9vh rgb(0 0 0 / 0.6); }
.caption { position: fixed; left: 7vh; bottom: 7.5vh; display: grid; gap: 1vh; max-width: 90vh; text-shadow: 0 0.1vh 1vh rgb(0 0 0 / 0.65); }
.caption i { width: 7vh; height: 0.35vh; background: var(--accent-hi); transform-origin: left; }
.caption p { color: #fff; font: 700 3.7vh/1.25 var(--font-sans); letter-spacing: -0.01em; }
.caption small { color: rgb(255 255 255 / 0.85); font: 400 2.3vh/1.45 var(--font-sans); }
.label { display: grid; justify-items: center; white-space: nowrap; text-shadow: 0 0.1vh 0.7vh rgb(0 0 0 / 0.7); }
.label p { color: #fff; font: 700 2.5vh/1.3 var(--font-sans); }
.label small { color: rgb(255 255 255 / 0.85); font: 400 1.9vh/1.4 var(--font); }
.label i { width: 0.2vh; height: 5vh; margin-top: 0.8vh; background: rgb(255 255 255 / 0.85); transform-origin: top; }
</style>
