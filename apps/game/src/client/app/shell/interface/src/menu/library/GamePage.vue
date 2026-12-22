<script setup lang="ts">
import { computed, ref, watch } from "vue"
import { useBridge } from "../../bridge/use.ts"
import { useCache } from "../../cache/index.ts"
import { Games } from "../../game/games/index.ts"
import { useStore } from "../../game/store.ts"
import { Button, DetailHeader, DetailLayout, Markdown, Notice, SideCard, SideNav } from "../../kit/index.ts"
import { ICONS } from "../../kit/icons.ts"
import ModDependencies from "./ModDependencies.vue"

/**
 * A game's own page, laid out as a mod's (ModPage): its header with Play, its readme or the mods
 * it runs, the side card beside them. A game the install ships, for now: what the registry will
 * keep of a published one (pictures, videos, stars, versions) joins the side card when it does.
 */
type Tab = "readme" | "mods"
const props = defineProps<{ name: string; back: string }>()
const emit = defineEmits<{ back: []; mod: [name: string] }>()
const store = useStore()
const cache = useCache()
const games = Games({ bridge: useBridge(), store: store })
const listed = cache.cached("games.list")
const all = computed(() => store.mode === "game" ? cache.peek("games.list", {})?.value ?? null : listed.data.value)
const game = computed(() => all.value?.find((g) => g.name === props.name) ?? null)
const missing = computed(() => all.value !== null && !game.value ? `No game "${props.name}" on this install.` : listed.problem.value)
const tab = ref<Tab>("readme")
const tabs = computed(() => [
    { id: "readme" as const, label: "Readme", icon: ICONS.readme },
    { id: "mods" as const, label: "Mods", icon: ICONS.dependencies, count: game.value?.mods.length ?? null },
])
// what it refers to, each opening its page (shipped beside it, so no version to say), and what it carries itself
const needs = computed(() => (game.value?.mods ?? []).filter((m) => !m.own).map((m): [string, string] => [m.name, "shipped"]))
const own = computed(() => (game.value?.mods ?? []).filter((m) => m.own).map((m) => m.name))
const busy = computed(() => games.starting.value !== null || store.mode === "entering" || store.mode === "leaving")
watch(() => props.name, () => {
    tab.value = "readme"
    if (store.mode === "menu") void listed.run({})
}, { immediate: true })
</script>

<template>
    <DetailLayout :back="back" :ready="!!game" :problem="missing" @back="emit('back')">
        <template v-if="game">
            <DetailHeader :seed="game.name" :title="game.title" :address="game.package" :copies="game.package" :description="game.description">
                <template #badges><span class="badge lit">Official</span><span class="badge">Game</span></template>
                <template #actions>
                    <Button variant="primary" :busy="games.starting.value === game.name" :disabled="busy" @click="games.play(game.name)">Play »</Button>
                </template>
                <template #by>by <b>terraverse</b> · shipped with this install</template>
            </DetailHeader>
            <Notice v-if="games.problem.value" tone="danger">{{ games.problem.value }}</Notice>
            <Markdown v-if="tab === 'readme'" :source="readme(game.readme)" />
            <ModDependencies v-else :needs="needs" :own="own" @open="(n) => emit('mod', n)" />
        </template>
        <template #side>
            <SideCard v-if="game">
                <SideNav v-model="tab" :items="tabs" />
                <p class="note">{{ store.mode === "game" ? "Play saves and leaves the world you're in first." : "Its world is made the first time you play, and kept." }}</p>
            </SideCard>
        </template>
    </DetailLayout>
</template>

<script lang="ts">
/** The README to show: the header above already says the game's name, so its opening title goes. */
function readme(source: string | null): string {
    return source ? source.replace(/^\s*# [^\n]*\n+/, "") : "*No README yet.*"
}
</script>

<style scoped>
.note { margin: 0; color: var(--ink-faint); font-size: 0.75rem; line-height: 1.5; }
</style>
