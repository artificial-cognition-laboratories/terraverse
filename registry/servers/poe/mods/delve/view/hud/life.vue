<script setup lang="ts">
// Life (sprint 195): the hero's life in its orb, bottom left.
import Orb from "../parts/Orb.vue"

defineProps<{ hp: number; hpMax: number }>()
</script>

<template>
    <Orb :value="hp" :max="hpMax" tone="life" label="Life" />
</template>
