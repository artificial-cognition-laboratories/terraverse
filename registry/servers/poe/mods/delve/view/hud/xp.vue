<script setup lang="ts">
// Experience (sprint 195): a long thin bar over the hotbar, how far into this level, notched in tenths; the level
// at its left. A level gained flashes it.
import { computed, ref, watch } from "vue"

const props = defineProps<{ level: number; into: number; need: number }>()

const share = computed(() => (props.need > 0 ? Math.min(1, props.into / props.need) : 1))
const flash = ref(0)
watch(() => props.level, (now, before) => {
    if (before !== undefined && now > before) flash.value++
})
</script>

<template>
    <div class="xp">
        <span class="level">Lv {{ level }}</span>
        <div :key="flash" class="bar" :class="{ flash: flash > 0 }">
            <div class="fill" :style="{ width: `${share * 100}%` }" />
            <i v-for="n in 9" :key="n" class="notch" :style="{ left: `${n * 10}%` }" />
        </div>
        <span class="numbers">{{ need > 0 ? `${into} / ${need}` : "Top level" }}</span>
    </div>
</template>

<style scoped>
.xp { display: flex; align-items: center; gap: 0.6rem; }
.level { color: #e8c766; font: 0.75rem var(--font-display); text-shadow: 0 1px 0 #000; }
.numbers { min-width: 5rem; color: var(--ink-faint); font: 0.6rem var(--font-display); text-shadow: 0 1px 0 #000; }
.bar {
    position: relative; width: 30rem; height: 0.45rem; overflow: hidden;
    background: #07090d; border: 1px solid #2a2418; border-radius: var(--radius);
    box-shadow: 0 1px 0 rgb(255 255 255 / 0.05);
}
.fill { height: 100%; background: linear-gradient(#f3d77a, #b8892a); transition: width 0.4s ease-out; }
.notch { position: absolute; top: 0; width: 1px; height: 100%; background: rgb(0 0 0 / 0.55); }
.flash { animation: flash 1.2s ease-out; }
@keyframes flash { 0% { box-shadow: 0 0 1rem #f3d77a; } 100% { box-shadow: none; } }
</style>
