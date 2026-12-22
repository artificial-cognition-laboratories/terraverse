<script setup lang="ts">
import { type Component } from "vue"
import TerragenLab from "./TerragenLab.vue"
import FloragenLab from "./floragen/FloragenLab.vue"
import FaunagenLab from "./faunagen/FaunagenLab.vue"
import EffectsLab from "./effects/EffectsLab.vue"
import SoundLab from "./sound/SoundLab.vue"
import MaterialsLab from "./materials/MaterialsLab.vue"
import HerbgenLab from "./herbgen/HerbgenLab.vue"

/** The lab the page was opened for (lab.html#<name>, as `terraverse --lab <name>` loads it). */
const LABS: Record<string, Component> = { terragen: TerragenLab, floragen: FloragenLab, faunagen: FaunagenLab, effects: EffectsLab, sound: SoundLab, materials: MaterialsLab, herbgen: HerbgenLab }
const name = window.location.hash.slice(1)
const lab = LABS[name]
if (!lab) throw new Error(`lab.html#${name}: no such lab (there's ${Object.keys(LABS).join(", ")})`)
</script>

<template>
    <component :is="lab" />
</template>
