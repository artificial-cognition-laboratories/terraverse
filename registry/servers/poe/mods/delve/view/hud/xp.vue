<script setup lang="ts">
// Experience (sprint 195): a thin bar the hotbar's width, sitting on it, how far into this level, notched in tenths;
// the level over its middle, how far along at its right. A level gained flashes it.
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
        <div class="over">
            <span class="level">{{ level }}</span>
            <span class="numbers">{{ need > 0 ? `${into} / ${need}` : "Top" }}</span>
        </div>
        <div :key="flash" class="bar" :class="{ flash: flash > 0 }">
            <div class="fill" :style="{ width: `${share * 100}%` }" />
            <i v-for="n in 9" :key="n" class="notch" :style="{ left: `${n * 10}%` }" />
        </div>
    </div>
</template>

<style scoped>
/* the hotbar's width (the game's cell.css: nine 2.75rem cells, their 0.25rem gaps, its hairline) */
.xp { display: grid; gap: 0.2rem; width: calc(2.75rem * 9 + 0.25rem * 10 + 2px); }
.over { position: relative; height: 1.15rem; }
.level {
    position: absolute; left: 50%; bottom: 0; transform: translateX(-50%);
    color: #e8c766; font: 1.05rem var(--font-display); text-shadow: 0 1px 0 #000;
}
.numbers { position: absolute; right: 0.1rem; bottom: 0.05rem; color: var(--ink); font: 0.7rem var(--font-display); text-shadow: 0 1px 0 #000, 0 0 3px #000; }
.bar {
    position: relative; height: 0.6rem; overflow: hidden;
    background: #07090d; border: 1px solid #2a2418; border-radius: var(--radius);
}
.fill { height: 100%; background: linear-gradient(#f3d77a, #b8892a); transition: width 0.4s ease-out; }
.notch { position: absolute; top: 0; width: 1px; height: 100%; background: rgb(0 0 0 / 0.55); }
.flash { animation: flash 1.2s ease-out; }
@keyframes flash { 0% { box-shadow: 0 0 1rem #f3d77a; } 100% { box-shadow: none; } }
</style>
