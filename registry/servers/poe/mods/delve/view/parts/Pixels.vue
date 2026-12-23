<script setup lang="ts">
// A small pixel picture (sprint 195): rows of letters, each a colour of `palette` ("." none), drawn crisp at
// `size`. The flasks, coins and spell glyphs are these.
import { computed } from "vue"

const props = defineProps<{ rows: readonly string[]; palette: Record<string, string>; size: string }>()

const cells = computed(() => props.rows.flatMap((row, y) =>
    [...row].flatMap((ch, x) => (props.palette[ch] ? [{ x: x, y: y, c: props.palette[ch]! }] : []))))
const w = computed(() => Math.max(...props.rows.map(r => r.length)))
</script>

<template>
    <svg :viewBox="`0 0 ${w} ${rows.length}`" :style="{ width: size, height: `calc(${size} * ${rows.length} / ${w})` }"
        shape-rendering="crispEdges" aria-hidden="true">
        <rect v-for="(p, i) in cells" :key="i" :x="p.x" :y="p.y" width="1" height="1" :fill="p.c" />
    </svg>
</template>

<style scoped>
svg { display: block; image-rendering: pixelated; }
</style>
