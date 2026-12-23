<script setup lang="ts">
// A boss (sprint 195): its name over a long bar of its life, top of the screen, while a hero's near its lair.
import { computed } from "vue"

const props = defineProps<{ name: string; hp: number; hpMax: number }>()
const share = computed(() => (props.hpMax > 0 ? Math.max(0, props.hp / props.hpMax) : 0))
</script>

<template>
    <div class="boss">
        <span class="name">{{ name }}</span>
        <div class="bar">
            <div class="lag" :style="{ width: `${share * 100}%` }" />
            <div class="fill" :style="{ width: `${share * 100}%` }" />
        </div>
        <span class="numbers">{{ hp }} / {{ hpMax }}</span>
    </div>
</template>

<style scoped>
.boss { display: grid; justify-items: center; gap: 0.3rem; padding-top: 0.6rem; }
.name {
    color: #f0d9a8; font: 1.1rem var(--font-display); letter-spacing: 0.12em; text-transform: uppercase;
    text-shadow: 0 2px 0 #000, 0 0 0.8rem rgb(210 44 65 / 0.6);
}
.bar {
    position: relative; width: 36rem; height: 0.9rem; overflow: hidden;
    background: #0a0507; border: 1px solid #4a1c22; border-radius: var(--radius);
    box-shadow: 0 0 0 1px #000, inset 0 1px 0 rgb(255 255 255 / 0.05);
}
.lag, .fill { position: absolute; left: 0; top: 0; height: 100%; }
/* the bar falls at once; what was lost drains after it */
.lag { background: #e8c766; transition: width 0.9s ease-in 0.3s; }
.fill { background: linear-gradient(#e23a4e, #8a1222); }
.numbers { color: var(--ink-faint); font: 0.6rem var(--font-display); text-shadow: 0 1px 0 #000; }
</style>
