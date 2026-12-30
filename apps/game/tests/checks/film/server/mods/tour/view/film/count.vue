<script setup lang="ts">
import { useFilm } from "@terraverse/view"

defineProps<{ of: number }>()
const film = useFilm()
</script>

<template><p>{{ of }} · {{ film.t.toFixed(2) }}</p></template>

<style scoped>
p { position: fixed; right: 40px; top: 40px; margin: 0; color: #402; font-size: 40px; animation: slide 1s linear; }
@keyframes slide { from { transform: translateX(-200px); } to { transform: none; } }
</style>
