<script setup lang="ts">
// A shop (sprint 196): its wares in sections, a cell each in the inventory's look, the hero's purse at the top. The
// server decides each sale; this only asks, and shows what it's sent next.
import { computed } from "vue"
import Pixels from "./parts/Pixels.vue"
import { COIN } from "./parts/glyphs"

type Ware = { id: string; name: string; says: string; cost: number; section: string; why: string | null }
const props = defineProps<{ title: string; coins: number; wares: Ware[] }>()
defineEmits<{ buy: [id: string] }>()

const sections = computed(() => {
    const out = new Map<string, Ware[]>()
    for (const w of props.wares) out.set(w.section, [...(out.get(w.section) ?? []), w])
    return [...out]
})
const state = (w: Ware) => (w.why ? "shut" : props.coins < w.cost ? "short" : "open")
</script>

<template>
    <div class="frame">
        <header class="strip">
            <strong>{{ title }}</strong>
            <span class="purse"><Pixels :rows="COIN.rows" :palette="COIN.palette" size="0.9rem" />{{ coins }}</span>
        </header>
        <section v-for="[name, wares] in sections" :key="name" class="strip">
            <h3>{{ name }}</h3>
            <div class="wares">
                <button v-for="w in wares" :key="w.id" type="button" :class="['ware', state(w)]" :disabled="state(w) !== 'open'"
                    :title="w.why ?? (state(w) === 'short' ? `${w.cost - coins} coins short` : `Buy for ${w.cost}`)" @click="$emit('buy', w.id)">
                    <span class="name">{{ w.name }}</span>
                    <span class="says">{{ w.says }}</span>
                    <span class="cost"><Pixels :rows="COIN.rows" :palette="COIN.palette" size="0.65rem" />{{ w.why ?? w.cost }}</span>
                </button>
            </div>
        </section>
    </div>
</template>

<style scoped>
/* the inventory's look: one gap everywhere, strips of glass, cells with a hairline */
.frame {
    --gap: 0.4rem;
    display: grid; gap: var(--gap); padding: var(--gap); width: 640px; max-height: 620px; overflow-y: auto;
    background: rgb(4 7 11 / 0.72); border: 1px solid var(--glass-edge); border-radius: var(--radius);
}
.strip { display: grid; gap: 0.25rem; padding: 0.35rem; border: 1px solid rgb(231 237 244 / 0.06); border-radius: var(--radius); background: rgb(231 237 244 / 0.025); }
header.strip { display: flex; align-items: center; justify-content: space-between; }
header strong { color: var(--ink); font: 0.85rem var(--font-display); letter-spacing: 0.06em; }
.purse { display: flex; align-items: center; gap: 0.3rem; color: #f3d77a; font: 0.85rem var(--font-display); }
h3 { margin: 0; color: var(--ink-faint); font: 0.55rem var(--font-display); text-transform: uppercase; letter-spacing: 0.12em; }
.wares { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 0.25rem; }
.ware {
    display: grid; gap: 0.15rem; min-width: 0; padding: 0.4rem; text-align: left; cursor: pointer;
    background: rgb(231 237 244 / 0.025); border: 1px solid rgb(231 237 244 / 0.06); border-radius: var(--radius); color: var(--ink);
}
.ware.open:hover { border-color: rgb(231 237 244 / 0.3); background: rgb(231 237 244 / 0.05); }
.ware.short, .ware.shut { cursor: default; opacity: 0.55; }
.name { overflow: hidden; font: 0.75rem var(--font); white-space: nowrap; text-overflow: ellipsis; }
.says { overflow: hidden; color: var(--ink-faint); font: 0.62rem var(--font); white-space: nowrap; text-overflow: ellipsis; }
.cost { display: flex; align-items: center; gap: 0.25rem; color: #f3d77a; font: 0.65rem var(--font-display); }
.ware.shut .cost { color: var(--ink-faint); }
</style>
