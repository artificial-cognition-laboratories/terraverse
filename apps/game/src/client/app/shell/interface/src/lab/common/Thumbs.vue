<script setup lang="ts">
import { ref } from "vue"

/**
 * A row of cells the engine draws a lab's specimens under (each a view of its own): the page draws only their frames and
 * captions, and takes their clicks (a cell's all but clear fill is the page's, so the click is too).
 */
defineProps<{ cells: { caption: string; title?: string; dead?: string | null; on?: boolean }[]; columns: number }>()
const emit = defineEmits<{ pick: [index: number] }>()
// by index (a v-for's ref array isn't kept in its order)
const els = ref<(HTMLElement | null)[]>([])
const set = (i: number, el: unknown) => { els.value[i] = el instanceof HTMLElement ? el : null }
defineExpose({ els: els })
</script>

<template>
    <div class="thumbs" :style="{ gridTemplateColumns: `repeat(${columns}, minmax(0, 1fr))` }">
        <button v-for="(c, i) in cells" :key="i" :ref="(el) => set(i, el)" type="button" class="cell" :class="{ on: c.on }" :title="c.title ?? c.caption" @click="emit('pick', i)">
            <span v-if="c.dead" class="dead">{{ c.dead }}</span>
            <span class="caption">{{ c.caption }}</span>
        </button>
    </div>
</template>

<style scoped>
.thumbs { display: grid; gap: 6px; height: 100%; min-height: 0; }
/* (its fill is nearly clear: the plant under it shows, and the page still takes its click) */
.cell { position: relative; min-width: 0; min-height: 0; padding: 0; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(0 0 0 / 0.012); cursor: pointer; }
.cell:hover, .cell.on { border-color: var(--accent-hi); }
.caption { position: absolute; left: 4px; right: 4px; bottom: 3px; overflow: hidden; color: var(--ink-dim); font: 0.6rem var(--font-display); white-space: nowrap; text-overflow: ellipsis; text-align: left; }
.dead { position: absolute; inset: 0; display: grid; place-items: center; color: var(--danger); font-size: 0.66rem; }
</style>
