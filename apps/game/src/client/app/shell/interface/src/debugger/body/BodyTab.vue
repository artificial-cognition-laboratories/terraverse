<script setup lang="ts">
/**
 * Your figure (bridge/motion.h, client/world/player/figure_inspect.h): the roles it plays down the side, strides
 * then moves, and for the one picked, its variants to choose between. Choosing swaps it in at once for every figure,
 * so walk about in the world and step through them (↑ ↓); "make default" keeps it in picks.json for the next
 * bake. Under them, what your figure is doing now, with the picked role lit where it's in play.
 */
import { computed, ref, watch } from "vue"
import type { BodyStoreHandle } from "./store.ts"
import FigureNow from "./FigureNow.vue"
import VariantList from "./VariantList.vue"

const props = defineProps<{ body: BodyStoreHandle }>()
const roles = computed(() => props.body.motion.value?.roles ?? [])
const groups = computed(() => [
    { title: "Strides", roles: roles.value.filter((r) => r.kind === "cycle") },
    { title: "Moves", roles: roles.value.filter((r) => r.kind === "clip") },
])
const picked = ref<string | null>(null)
watch(roles, (now) => {
    if (picked.value === null || !now.some((r) => r.role === picked.value)) picked.value = now[0]?.role ?? null
}, { immediate: true })
const role = computed(() => roles.value.find((r) => r.role === picked.value) ?? null)
const error = ref<string | null>(null)
const run = async (done: Promise<unknown>) => {
    error.value = null
    try {
        await done
    } catch (e) {
        error.value = e instanceof Error ? e.message : String(e)
    }
}
// ↑ ↓ along the roles, as the variants' own list does along its variants
const step = (by: number) => {
    const all = groups.value.flatMap((g) => g.roles)
    const at = all.findIndex((r) => r.role === picked.value)
    const next = all[Math.min(all.length - 1, Math.max(0, at + by))]
    if (next) picked.value = next.role
}
</script>

<template>
    <div class="body-tab">
        <template v-if="body.motion.value">
            <nav class="roles" tabindex="0" aria-label="Roles" @keydown.up.prevent="step(-1)" @keydown.down.prevent="step(1)">
                <section v-for="g in groups" :key="g.title">
                    <h4>{{ g.title }}</h4>
                    <button v-for="r in g.roles" :key="r.role" :class="{ on: r.role === picked }" @click="picked = r.role">
                        <span class="name">{{ r.role.replaceAll("_", " ") }}</span>
                        <span v-if="r.variants.some((v) => v.score !== undefined && !v.kept)" class="new" :title="`${r.variants.filter((v) => v.score !== undefined && !v.kept).length} candidates to look at`">{{ r.variants.filter((v) => v.score !== undefined && !v.kept).length }}</span>
                        <span class="variant" :class="{ off: r.chosen !== r.default }" :title="r.chosen !== r.default ? `trying ${r.chosen}; ${r.default} ships` : ''">{{ r.chosen }}</span>
                    </button>
                </section>
            </nav>
            <div class="main">
                <VariantList v-if="role" :role="role" :saves="body.motion.value.saves"
                    @choose="(v) => role && run(body.choose(role.role, v))" @make-default="role && run(body.makeDefault(role.role))"
                    @keep="(v) => role && run(body.keep(role.role, v))" @reject="(v) => role && run(body.reject(role.role, v))" />
                <p v-if="error" class="error">{{ error }}</p>
                <FigureNow :figure="body.figure.value" :picked="picked" />
            </div>
        </template>
        <p v-else class="none">No moves yet: the catalogue shows here once the engine has described it.</p>
    </div>
</template>

<style scoped>
.body-tab { display: flex; height: 100%; min-height: 0; }
.roles { flex: none; width: 190px; overflow-y: auto; border-right: 1px solid var(--dt-line); background: var(--dt-rail); padding: 6px 0 12px; outline: none; }
.roles:focus-visible { box-shadow: inset 0 0 0 1px var(--dt-accent); }
h4 { margin: 10px 12px 4px; font-size: 10px; font-weight: 600; letter-spacing: 0.04em; text-transform: uppercase; color: var(--dt-faint); }
.roles button { display: flex; justify-content: space-between; gap: 8px; width: 100%; min-width: 0; padding: 4px 12px; border: 0; background: none;
    color: var(--dt-dim); font: inherit; font-size: 12px; text-align: left; cursor: default; }
.roles button:hover { background: var(--dt-hover); color: var(--dt-ink); }
.roles button.on { background: var(--dt-held); color: var(--dt-ink); }
.name { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.variant { flex: none; font-size: 10px; color: var(--dt-faint); }
.new { flex: none; margin-left: auto; padding: 0 4px; font-size: 10px; color: var(--dt-ink); background: var(--dt-held); border: 1px solid var(--dt-accent); }
.variant.off { color: var(--dt-warn); }
.main { flex: 1; min-width: 0; overflow-y: auto; }
.error { margin: 8px 14px 0; padding: 6px 8px; font-size: 11px; color: var(--dt-error); background: var(--dt-error-bg); }
.none { margin: 24px 14px; font-size: 12px; color: var(--dt-dim); }
</style>
