<script setup lang="ts">
/**
 * The motion library (bridge/motion.h, motion_preview.h, client/world/player/figure_inspect.h): the viewer on top,
 * 16:10, playing the clip looked at; under it a tab for each category (walk, jog, crouch…), its slots and their clips,
 * and one for what your own figure's doing now. Looking at a clip doesn't change the game; making it active does,
 * for every figure, till the game's closed. Wide (docked along the bottom) the viewer sits beside them.
 */
import { computed, ref, watch } from "vue"
import SubTabs from "../kit/SubTabs.vue"
import { families } from "./families.ts"
import FigureNow from "./FigureNow.vue"
import MoveList from "./MoveList.vue"
import type { BodyStoreHandle } from "./store.ts"
import Viewer from "./Viewer.vue"

const props = defineProps<{ body: BodyStoreHandle }>()
const roles = computed(() => props.body.motion.value?.roles ?? [])
const groups = computed(() => families.of(roles.value))
const tabs = computed(() => [...groups.value.map((g) => ({ id: g.id, label: g.label })), { id: "now", label: "Now" }])
const view = ref<string>("walk")
const group = computed(() => groups.value.find((g) => g.id === view.value) ?? null)
watch(groups, (now) => {
    if (view.value !== "now" && !now.some((g) => g.id === view.value)) view.value = now[0]?.id ?? "now"
}, { immediate: true })

// the clip looked at: a category's first slot's active one till another's clicked, and one discarded gives way
const seen = ref<{ role: string; variant: string } | null>(null)
watch([group, roles], ([g]) => {
    const s = seen.value
    const r = s && g?.roles.find((r) => r.role === s.role)
    if (r && r.variants.some((v) => v.id === s.variant)) return
    const first = r ?? g?.roles[0]
    seen.value = first ? { role: first.role, variant: first.chosen } : null
}, { immediate: true })
const role = computed(() => roles.value.find((r) => r.role === seen.value?.role) ?? null)
const compare = ref(false)
const error = ref<string | null>(null)

const run = async (done: Promise<unknown>) => {
    error.value = null
    try {
        await done
    } catch (e) {
        error.value = e instanceof Error ? e.message : String(e)
    }
}
// what the viewer plays: the clip looked at, with what's active in game behind it when comparing
const ghost = computed(() => (compare.value && role.value && seen.value && role.value.chosen !== seen.value.variant ? role.value.chosen : null))
// (keyed by a string: the library's described again often, and only what plays changing starts it again)
watch(() => (seen.value ? `${seen.value.role}/${seen.value.variant}/${ghost.value ?? ""}` : null), (now) => {
    if (now && seen.value) void run(props.body.play(seen.value.role, seen.value.variant, ghost.value))
}, { immediate: true })

const see = (r: string, v: string) => (seen.value = { role: r, variant: v })
const activate = (r: string, v: string) => {
    see(r, v)
    void run(props.body.choose(r, v))
}
const discard = (r: string, v: string) => void run(props.body.discard(r, v))
</script>

<template>
    <div class="body-tab">
        <template v-if="body.motion.value">
            <Viewer class="top" :body="body" :role="role" :seen="seen?.variant ?? null" :preview="body.preview.value" :compare="compare"
                @compare="(on) => (compare = on)" @act="run" />
            <div class="lower">
                <div class="views">
                    <SubTabs v-model="view" :tabs="tabs" label="Categories" />
                    <p v-if="error" class="error">{{ error }}</p>
                </div>
                <div class="scroll">
                    <MoveList v-if="group" :roles="group.roles" :seen="seen" :discards="body.motion.value.discards"
                        @see="see" @activate="activate" @discard="discard" />
                    <FigureNow v-else :figure="body.figure.value" :picked="seen?.role ?? null" />
                </div>
            </div>
        </template>
        <p v-else class="none">No moves yet: the library shows here once the engine has described it.</p>
    </div>
</template>

<style scoped>
.body-tab { container-type: size; display: grid; grid-template-rows: auto minmax(0, 1fr); grid-template-columns: minmax(0, 1fr); height: 100%; min-height: 0; }
.top { min-height: 0; align-self: start; border-bottom: 1px solid var(--dt-line); } /* (start: stretched to its row, a grid item drops its aspect ratio) */
/* the page is see-through over the viewer only (DebuggerPanel's see-through): the rest paints its own glass */
.lower { display: flex; flex-direction: column; min-width: 0; min-height: 0; background: var(--dt-bg); }
.views { display: flex; align-items: center; gap: 10px; flex: none; height: 30px; min-width: 0; overflow-x: auto; border-bottom: 1px solid var(--dt-line); background: var(--dt-rail); }
.scroll { flex: 1; min-height: 0; overflow-y: auto; }
.error { margin: 0 10px 0 auto; font-size: 11px; color: var(--dt-error); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; min-width: 0; }
.none { margin: 0; background: var(--dt-bg); padding: 24px 14px; height: 100%; font-size: 12px; color: var(--dt-dim); }
/* docked along the bottom, wide and short: the viewer beside the list, not over it */
@container (min-aspect-ratio: 2 / 1) {
    .body-tab { grid-template-rows: minmax(0, 1fr); grid-template-columns: minmax(320px, 1fr) minmax(320px, 1fr); }
    .top { border-bottom: 0; border-right: 1px solid var(--dt-line); aspect-ratio: auto; max-height: none; align-self: stretch; }
}
</style>
