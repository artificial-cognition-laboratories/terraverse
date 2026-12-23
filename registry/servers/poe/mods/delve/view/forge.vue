<script setup lang="ts">
// The forge (sprint 195): its wares at their price against the hero's purse. The server decides each sale; this
// only asks, and shows what it's sent next.
import Pixels from "./parts/Pixels.vue"
import { COIN } from "./parts/glyphs"

type Ware = { id: string; name: string; cost: number; why: string | null }
defineProps<{ coins: number; wares: Ware[] }>()
defineEmits<{ buy: [id: string] }>()
</script>

<template>
    <div class="forge">
        <div class="purse">
            <Pixels :rows="COIN.rows" :palette="COIN.palette" size="1.1rem" />
            <span>{{ coins }}</span>
        </div>
        <ul>
            <li v-for="ware in wares" :key="ware.id">
                <span class="name">{{ ware.name }}</span>
                <span class="why">{{ ware.why ?? (coins < ware.cost ? `${ware.cost - coins} short` : "") }}</span>
                <Button :variant="coins >= ware.cost && !ware.why ? 'primary' : 'plain'" :disabled="!!ware.why" @click="$emit('buy', ware.id)">
                    {{ ware.cost }}
                </Button>
            </li>
        </ul>
    </div>
</template>

<style scoped>
.forge { display: grid; gap: 0.8rem; min-width: 24rem; }
.purse { display: flex; align-items: center; gap: 0.4rem; color: #f3d77a; font: 0.9rem var(--font-display); }
ul { display: grid; gap: 0.4rem; margin: 0; padding: 0; list-style: none; }
li { display: grid; grid-template-columns: minmax(0, 1fr) auto auto; gap: 0.8rem; align-items: center; }
.name { color: var(--ink); font: 0.9rem var(--font); }
.why { color: var(--ink-faint); font: 0.75rem var(--font); }
</style>
