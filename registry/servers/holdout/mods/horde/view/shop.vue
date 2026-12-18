<script setup lang="ts">
// The wall (sprint 187): what's for sale in the Store, at its price, against what you have. The server
// decides each sale; this only asks, and shows what it's sent next.
type Ware = { id: string; name: string; cost: number; why: string | null }

defineProps<{ points: number; wares: Ware[] }>()
defineEmits<{ buy: [id: string] }>()
</script>

<template>
    <div class="shop">
        <Readout :items="[{ label: 'Your points', value: String(points), lit: true }]" />
        <ul>
            <li v-for="ware in wares" :key="ware.id">
                <span class="name">{{ ware.name }}</span>
                <span class="why">{{ ware.why ?? "" }}</span>
                <Button :variant="points >= ware.cost && !ware.why ? 'primary' : 'plain'" :disabled="!!ware.why" @click="$emit('buy', ware.id)">
                    {{ ware.cost }}
                </Button>
            </li>
        </ul>
    </div>
</template>

<style scoped>
.shop { display: grid; gap: 0.8rem; min-width: 20rem; }
ul { display: grid; gap: 0.4rem; margin: 0; padding: 0; list-style: none; }
li { display: grid; grid-template-columns: minmax(0, 1fr) auto auto; gap: 0.8rem; align-items: center; }
.name { color: var(--ink); font: 0.9rem var(--font); }
.why { color: var(--ink-faint); font: 0.75rem var(--font); }
</style>
