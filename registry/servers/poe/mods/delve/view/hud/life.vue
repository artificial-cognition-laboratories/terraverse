<script setup lang="ts">
// Life (sprint 195): the hero's life in its orb, bottom left, and the flasks on their belt beside it, each as full
// as the draughts left in it.
import { computed } from "vue"
import Orb from "../parts/Orb.vue"
import Pixels from "../parts/Pixels.vue"
import { FLASK } from "../parts/glyphs"

type Flask = { id: string; name: string; fills: "life" | "mana"; charges: number; most: number }
const props = defineProps<{ hp: number; hpMax: number; flasks: Flask[] }>()

const LIQUID = { life: "#b8182c", mana: "#1f6cc4" } as const
// a flask's rows, its glass filled from the bottom as far as its draughts
function flask(f: Flask) {
    const inside = FLASK.map((r, y) => ({ r, y })).filter(({ r }) => r.includes("G"))
    const filled = Math.round(inside.length * (f.charges / Math.max(1, f.most)))
    const from = inside.length - filled
    return {
        rows: FLASK.map((row, y) => {
            const i = inside.findIndex(e => e.y === y)
            return i >= from && i >= 0 ? row.replace(/G/g, "L") : row
        }),
        palette: { K: "#0b0d12", C: "#7a5a2c", G: "#151a24", L: LIQUID[f.fills] },
    }
}
const drawn = computed(() => props.flasks.map(f => ({ f: f, ...flask(f) })))
</script>

<template>
    <div class="life">
        <Orb :value="hp" :max="hpMax" tone="life" label="Life" />
        <div class="belt">
            <div v-for="(d, i) in drawn" :key="d.f.id" class="flask">
                <Pixels :rows="d.rows" :palette="d.palette" size="1.6rem" />
                <span class="key">{{ i + 1 }}</span>
                <span class="charges">{{ d.f.charges }}/{{ d.f.most }}</span>
            </div>
        </div>
    </div>
</template>

<style scoped>
.life { display: flex; align-items: flex-end; gap: 0.6rem; }
.belt {
    display: flex; gap: 0.45rem; padding: 0.5rem 0.6rem 0.4rem; margin-bottom: 1.4rem;
    background: var(--glass); border: 1px solid var(--glass-edge); border-radius: var(--radius);
}
.flask { display: grid; justify-items: center; gap: 0.15rem; }
.key { color: var(--ink); font: 0.6rem var(--font-display); }
.charges { color: var(--ink-faint); font: 0.55rem var(--font); }
</style>
