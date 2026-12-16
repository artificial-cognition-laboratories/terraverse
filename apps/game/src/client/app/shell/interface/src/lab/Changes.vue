<script setup lang="ts">
import { computed } from "vue"
import { Button, Notice, Segmented } from "../kit/index.ts"
import type { LabHandle } from "./lab.ts"

/**
 * What's changed in a lab and what to do with it: the knobs edited (from what's saved), the A/B
 * between the saved tuning and the edited, and saving into the checkout. The same for every lab.
 */
const props = defineProps<{ lab: LabHandle }>()
const knobs = computed(() => props.lab.knobs.value?.groups.flatMap((g) => g.knobs) ?? [])
const edited = computed(() => knobs.value.filter((k) => k.value !== k.saved))
const unbuilt = computed(() => knobs.value.filter((k) => k.saved !== k.shipped))
const SIDES = [{ value: "saved", label: "A · saved" }, { value: "edited", label: "B · edited" }] as const
const showing = computed({
    get: () => props.lab.knobs.value?.showing ?? null,
    set: (side) => { if (side) void props.lab.flip(side === "saved") },
})
</script>

<template>
    <div class="changes">
        <Segmented v-model="showing" :options="SIDES" size="sm" />
        <ul v-if="edited.length" class="list">
            <li v-for="k in edited" :key="k.name"><span class="name">{{ k.name }}</span> {{ k.saved }} → <b>{{ k.value }}</b></li>
        </ul>
        <p v-else class="none">Nothing edited: what's shown is what's saved.</p>
        <div class="actions">
            <Button size="sm" :disabled="!edited.length" @click="lab.reset()">Reset all</Button>
            <Button size="sm" variant="primary" :disabled="!edited.length" @click="lab.save()">Save</Button>
        </div>
        <Notice v-if="lab.saved.value" tone="warn">
            Saved {{ lab.saved.value.length }} into tuning.json. The next build makes this land for every code: the
            goldens move, and it rides the TF bump.
        </Notice>
        <p v-if="unbuilt.length" class="unbuilt">{{ unbuilt.length }} saved but not built yet: {{ unbuilt.map((k) => k.name).join(", ") }}</p>
        <Notice v-if="lab.problem.value" tone="danger">{{ lab.problem.value }}</Notice>
    </div>
</template>

<style scoped>
.changes { display: flex; flex-direction: column; gap: 10px; min-width: 0; }
.list { display: flex; flex-direction: column; gap: 4px; margin: 0; padding: 0; list-style: none; font-size: 0.72rem; }
.name { color: var(--ink-dim); }
b { color: var(--accent-hi); font-weight: 400; }
.none, .unbuilt { margin: 0; color: var(--ink-faint); font-size: 0.7rem; }
.actions { display: flex; justify-content: flex-end; gap: 8px; }
</style>
