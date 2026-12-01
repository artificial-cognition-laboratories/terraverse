<script setup lang="ts">
import { computed } from "vue"
import { Readout } from "../kit"
import type { StateSections } from "../bridge"

/** Flying: the speed set against the speed it's going, how high, and the orbit that makes (lit once it's clear of the ground). */
const props = defineProps<{ flight: Extract<StateSections["flight"], { flying: true }> }>()

const metres = (m: number | null) => m === null ? "–" : Math.abs(m) >= 10000 ? `${(m / 1000).toFixed(1)} km` : `${Math.round(m)} m`
const items = computed(() => {
    const f = props.flight
    const orbiting = f.periapsis !== null && f.periapsis > 0
    return [
        { label: "set", value: `${f.cruise} m/s` },
        { label: "speed", value: f.speed === null ? "–" : `${f.speed} m/s` },
        { label: "altitude", value: metres(f.altitude) },
        f.bound
            ? { label: "apoapsis", value: metres(f.apoapsis) }
            : { label: "apoapsis", value: "escaping", lit: true },
        { label: "periapsis", value: metres(f.periapsis), lit: orbiting },
    ]
})
</script>

<template>
    <Readout :items="items" />
</template>
