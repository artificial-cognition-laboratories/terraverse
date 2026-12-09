<script setup lang="ts">
import { computed } from "vue"
import { Readout } from "../kit"
import type { UiValues } from "../bridge"

/** A gun held: what's loaded of what it holds, and the rounds carried for it (sprint 154). */
const props = defineProps<{ held: UiValues["arms.held"] }>()

const items = computed(() => [
    props.held.reloading
        ? { label: "loading", value: `${props.held.loaded} / ${props.held.magazine}`, lit: true }
        : { label: "loaded", value: `${props.held.loaded} / ${props.held.magazine}`, lit: props.held.loaded === 0 },
    { label: "carried", value: `${props.held.carried}` },
])
</script>

<template>
    <Readout :items="items" />
</template>
