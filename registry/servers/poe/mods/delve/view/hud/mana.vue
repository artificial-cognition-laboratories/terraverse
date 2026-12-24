<script setup lang="ts">
// Mana (sprint 195): the hero's mana in its orb, bottom right.
import Orb from "../parts/Orb.vue"

defineProps<{ mana: number; manaMax: number }>()
</script>

<template>
    <Orb :value="mana" :max="manaMax" tone="mana" label="Mana" />
</template>
