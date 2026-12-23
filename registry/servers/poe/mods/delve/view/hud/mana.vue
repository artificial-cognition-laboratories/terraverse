<script setup lang="ts">
// Mana (sprint 195): the hero's mana in its orb, bottom right, and their spell slots beside it: each spell's glyph,
// the key it's on and what it costs. A spell they don't carry yet is shown locked, a reason to go to the forge.
import Orb from "../parts/Orb.vue"
import Pixels from "../parts/Pixels.vue"
import { GLYPHS } from "../parts/glyphs"

type Spell = { id: string; name: string; tone: "cold" | "fire" | "storm"; cost: number; key: string; held: boolean; dry?: boolean }
defineProps<{ mana: number; manaMax: number; spells: Spell[] }>()
</script>

<template>
    <div class="mana">
        <div class="slots">
            <div v-for="s in spells" :key="s.id" class="slot" :class="[s.tone, { locked: !s.held, dry: s.held && s.dry }]" :title="s.name">
                <Pixels v-if="s.held" :rows="GLYPHS[s.tone].rows" :palette="GLYPHS[s.tone].palette" size="1.5rem" />
                <Pixels v-else :rows="GLYPHS.lock.rows" :palette="GLYPHS.lock.palette" size="1.1rem" />
                <span v-if="s.key" class="key">{{ s.key }}</span>
                <span class="cost">{{ s.cost }}</span>
            </div>
        </div>
        <Orb :value="mana" :max="manaMax" tone="mana" label="Mana" />
    </div>
</template>

<style scoped>
.mana { display: flex; align-items: flex-end; gap: 0.6rem; }
.slots {
    display: flex; gap: 0.3rem; padding: 0.35rem; margin-bottom: 1.4rem;
    background: var(--glass); border: 1px solid var(--glass-edge); border-radius: var(--radius);
}
.slot {
    position: relative; display: grid; place-items: center; width: 2.6rem; height: 2.6rem;
    background: radial-gradient(circle at 50% 40%, #1a2030, #090b10 75%);
    border: 1px solid #2c3240; border-radius: var(--radius);
    box-shadow: inset 0 1px 0 rgb(255 255 255 / 0.06);
}
.slot.fire { border-color: #6a2a18; box-shadow: inset 0 0 0.6rem rgb(240 122 34 / 0.25); }
.slot.cold { border-color: #22466a; box-shadow: inset 0 0 0.6rem rgb(120 190 255 / 0.25); }
.slot.storm { border-color: #3e3468; box-shadow: inset 0 0 0.6rem rgb(180 160 255 / 0.25); }
.slot.locked { border-color: #1e222b; box-shadow: none; opacity: 0.7; }
.slot.dry { filter: saturate(0.3) brightness(0.7); }
.key {
    position: absolute; left: 0.15rem; top: 0.05rem; color: var(--ink);
    font: 0.55rem var(--font-display); text-shadow: 0 1px 0 #000;
}
.cost {
    position: absolute; right: 0.15rem; bottom: 0.05rem; color: #7cc0ff;
    font: 0.55rem var(--font-display); text-shadow: 0 1px 0 #000;
}
</style>
