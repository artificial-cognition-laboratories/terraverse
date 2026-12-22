<script setup lang="ts">
import { computed, onActivated, onMounted } from "vue"
import { useCache } from "../../cache/index.ts"
import { useStore } from "../../game/store.ts"
import { Card, CardSlot, Notice, Shelf } from "../../kit/index.ts"

/**
 * The games this install ships (games.list), drawn as the mods are, each opening its own page:
 * a row (`limit` wide; `more`, a See all to the Games page) or the Games page (every one). Asked for live in
 * the menu; inside a world the menu isn't there to answer, so what it last said is shown.
 */
const props = withDefaults(defineProps<{ title: string; limit?: number | null; more?: boolean }>(), { limit: null, more: false })
const emit = defineEmits<{ open: [name: string]; more: [] }>()
const WIDTH = 4
const store = useStore()
const cache = useCache()
const listed = cache.cached("games.list")
const all = computed(() => store.mode === "game" ? cache.peek("games.list", {})?.value ?? null : listed.data.value)
const shown = computed(() => props.limit === null ? all.value ?? [] : (all.value ?? []).slice(0, props.limit))
// filled out to the row's width, as the mod shelves are
const slots = computed(() => Math.max(0, (props.limit ?? WIDTH) - shown.value.length) % WIDTH)
function refresh() { if (store.mode === "menu") void listed.run({}) }
onMounted(refresh)
onActivated(refresh)
</script>

<template>
    <Shelf :title="title" :more="more ? 'See all' : null" @more="emit('more')">
        <Card v-for="g in shown" :key="g.name" :title="g.title" :seed="g.name" :by="g.package" :description="g.description"
            :badges="['Official']" @open="emit('open', g.name)">
            <template #meta><span>{{ g.mods.length }} mods</span><span class="tag">Game</span></template>
        </Card>
        <CardSlot v-for="n in slots" :key="'slot' + n" />
    </Shelf>
    <Notice v-if="listed.problem.value && store.mode === 'menu'" tone="danger">The games couldn't be listed: {{ listed.problem.value }}</Notice>
    <p v-else-if="all !== null && !all.length" class="none">This install ships no games.</p>
</template>

<style scoped>
.none { margin: 0.75rem 0 0; color: var(--ink-faint); font-size: 0.72rem; }
</style>
