<script setup lang="ts">
/** A box of code (JSON, a definition) edited as text: monospaced, filling the height it's given, never wrapping;
 * Tab indents rather than leaving it. `wrong` marks it as not taken (the reason is shown beside it). */
defineProps<{ wrong?: boolean }>()
const model = defineModel<string>({ required: true })

function tab(event: KeyboardEvent) {
    const area = event.target as HTMLTextAreaElement
    const start = area.selectionStart, end = area.selectionEnd
    model.value = model.value.slice(0, start) + "  " + model.value.slice(end)
    requestAnimationFrame(() => { area.selectionStart = area.selectionEnd = start + 2 })
}
</script>

<template>
    <textarea v-model="model" class="code" :class="{ wrong }" spellcheck="false" wrap="off" @keydown.tab.prevent="tab" />
</template>

<style scoped>
.code { flex: 1; min-width: 0; min-height: 0; padding: 0.6rem 0.75rem; border: 1px solid var(--glass-edge); border-radius: var(--radius); background: rgb(4 7 11 / 0.6); color: var(--ink); font: 0.72rem/1.45 var(--font); white-space: pre; overflow: auto; resize: none; outline: none; tab-size: 2; }
.code:focus { border-color: var(--edge-lit-hi); }
.code.wrong { border-color: var(--danger); }
</style>
