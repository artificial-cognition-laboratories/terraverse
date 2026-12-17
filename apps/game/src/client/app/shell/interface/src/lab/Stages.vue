<script setup lang="ts">
import { ref, watch } from "vue"
import type { BridgeHandle } from "../bridge/index.ts"
import { Button } from "../kit/index.ts"

/**
 * The grid's making, stage by stage (lab/terragen/stages.h; sprint 180, step 5): plates, coasts, scour, each round
 * of erosion, water, scrubbed through as a shaded map, all on one height scale. Made on asking (a grid built afresh).
 */
const props = defineProps<{ bridge: BridgeHandle; code: string }>()
const names = ref<string[] | null>(null)
const index = ref(0)
const canvas = ref<HTMLCanvasElement | null>(null)
const busy = ref(false)
const problem = ref<string | null>(null)
const WIDTH = 720

async function make() {
    busy.value = true
    try {
        names.value = await props.bridge.send("lab.stages", {})
        index.value = names.value.length - 1
        await draw()
    } catch (error) { problem.value = String(error) } finally { busy.value = false }
}
async function draw() {
    const map = await props.bridge.send("lab.stage", { index: index.value, width: WIDTH })
    const c = canvas.value
    if (!c) return
    c.width = map.width
    c.height = map.height
    const bytes = Uint8ClampedArray.from(atob(map.rgba), (ch) => ch.charCodeAt(0))
    c.getContext("2d")?.putImageData(new ImageData(bytes, map.width, map.height), 0, 0)
}
watch(index, () => { if (names.value) draw().catch((error: unknown) => { problem.value = String(error) }) })
watch(() => props.code, () => { names.value = null })
</script>

<template>
    <div class="stages">
        <Button v-if="!names" size="sm" :disabled="busy" @click="make">{{ busy ? "making…" : "Make the stages" }}</Button>
        <template v-else>
            <canvas ref="canvas" />
            <input v-model.number="index" type="range" min="0" :max="names.length - 1" step="1">
            <span class="name">{{ index + 1 }}/{{ names.length }} · {{ names[index] }}</span>
            <Button size="sm" :disabled="busy" @click="make">again</Button>
        </template>
        <p v-if="problem" class="problem">{{ problem }}</p>
    </div>
</template>

<style scoped>
.stages { display: flex; flex-direction: column; gap: 6px; min-width: 0; }
canvas { width: 100%; image-rendering: pixelated; }
.name { font: 0.72rem var(--font-mono); color: var(--ink-dim); }
.problem { margin: 0; color: #e39a7a; font-size: 0.7rem; }
</style>
