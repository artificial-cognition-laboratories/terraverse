<script setup lang="ts">
import { computed, ref } from "vue"
import type { BridgeHandle, LabCamera } from "../bridge/index.ts"
import { Button, Field } from "../kit/index.ts"

/**
 * Places kept to come back to (sprint 180, step 4): the camera as it is, named, for the world shown (its code), in
 * the page's storage. After a change, flip through them: the same range, the same delta, the same coast, seen the
 * same way. With A/B (Changes) the camera stays, so each is the saved tuning against the edited.
 */
const props = defineProps<{ bridge: BridgeHandle; code: string }>()
type Kept = { name: string; camera: LabCamera }
const KEPT = "terragen-lab:views"
const all = ref<Record<string, Kept[]>>(read())
const views = computed(() => all.value[props.code] ?? [])
const name = ref("")
const problem = ref<string | null>(null)

async function keep() {
    try {
        const camera = await props.bridge.send("lab.camera", {})
        if (!camera) return
        const named = name.value.trim() || `view ${views.value.length + 1}`
        all.value = { ...all.value, [props.code]: [...views.value.filter((v) => v.name !== named), { name: named, camera: camera }] }
        localStorage.setItem(KEPT, JSON.stringify(all.value))
        name.value = ""
        problem.value = null
    } catch (error) { problem.value = error instanceof Error ? error.message : String(error) }
}
function go(v: Kept) { props.bridge.send("lab.goto", v.camera).catch((error: unknown) => { problem.value = String(error) }) }
function drop(v: Kept) {
    all.value = { ...all.value, [props.code]: views.value.filter((k) => k !== v) }
    localStorage.setItem(KEPT, JSON.stringify(all.value))
}
function read(): Record<string, Kept[]> {
    try { return JSON.parse(localStorage.getItem(KEPT) ?? "{}") as Record<string, Kept[]> } catch { return {} }
}
</script>

<template>
    <div class="views">
        <div v-for="v in views" :key="v.name" class="row">
            <Button size="sm" class="go" @click="go(v)">{{ v.name }}</Button>
            <Button size="sm" @click="drop(v)">×</Button>
        </div>
        <Field v-model="name" label="Keep this view as" placeholder="the big range" @keydown.enter="keep">
            <template #action><Button size="sm" @click="keep">Keep</Button></template>
        </Field>
        <p v-if="problem" class="problem">{{ problem }}</p>
    </div>
</template>

<style scoped>
.views { display: flex; flex-direction: column; gap: 6px; min-width: 0; }
.row { display: flex; gap: 4px; min-width: 0; }
.go { flex: 1; min-width: 0; }
.problem { margin: 0; color: var(--danger, #e39a7a); font-size: 0.7rem; }
</style>
