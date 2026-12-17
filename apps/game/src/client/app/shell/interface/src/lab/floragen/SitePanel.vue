<script setup lang="ts">
import { computed, reactive, ref, watch } from "vue"
import type { FloraSite } from "../../bridge"
import { Button, Section, Slider, Toggle } from "../../kit/index.ts"
import { FLORA_PLACES, LIMITS } from "../../wiki/flora.ts"
import type { FloragenHandle } from "./floragen.ts"

/** Where the bench's plant stands, how old it is and when: a place to start from, then any of it by hand. Sent on release. */
const props = defineProps<{ lab: FloragenHandle }>()
const s = computed(() => props.lab.state.value)
const site = reactive<FloraSite>({ ...FLORA_PLACES[0]!.site })
const steep = ref(0.5)
const age = ref(0.6)
const season = ref(0.5)
watch(() => s.value?.specimen, (specimen) => {
    if (!specimen) return
    Object.assign(site, specimen.site)
    steep.value = specimen.ground.steep
    age.value = specimen.life.age
    season.value = specimen.life.season
}, { immediate: true })
const send = () => props.lab.move("floragen.site", { site: { ...site } })
const shape = computed(() => s.value?.specimen.ground.shape ?? "flat")
const stand = (on: string) => props.lab.move("floragen.ground", { shape: on, steep: steep.value })
const live = () => props.lab.move("floragen.life", { age: age.value, season: season.value })
function go(id: string) {
    const to = FLORA_PLACES.find((p) => p.id === id)
    if (!to) throw new Error(`no flora place ${id}`)
    props.lab.move("floragen.site", { site: { ...to.site } })
}
const individual = (by: number) => {
    const now = s.value?.specimen.individual ?? 1
    props.lab.move("floragen.individual", { individual: Math.max(0, now + by) })
}
const signed = (v: number) => v.toFixed(2)
const share = (v: number) => `${Math.round(v * 100)}%`
const ageOf = (v: number) => v < 0.2 ? "seedling" : v < 0.45 ? "young" : v < 0.8 ? "mature" : "ancient"
const seasonOf = (v: number) => ["midwinter", "late winter", "spring", "early summer", "midsummer", "late summer", "autumn", "early winter"][Math.min(7, Math.floor(v * 8 + 0.5) % 8)]!
</script>

<template>
    <div class="site">
        <p v-if="s && !s.lives" class="dead">It can't live here: {{ LIMITS[s.why] ?? s.why }}.</p>
        <Section title="Stands on">
            <div class="places">
                <Button v-for="g in s?.grounds ?? []" :key="g.id" size="sm" :variant="g.id === shape ? 'primary' : 'plain'" @click="stand(g.id)">{{ g.label }}</Button>
            </div>
            <Slider v-model="steep" label="How steep" :min="0" :max="1" :step="0.05" :format="share" @change="stand(shape)" />
        </Section>
        <Section title="This plant">
            <Slider v-model="age" label="Age" :min="0" :max="1" :step="0.05" :format="ageOf" @change="live" />
            <Slider v-model="season" label="Time of year" :min="0" :max="0.95" :step="0.05" :format="seasonOf" @change="live" />
            <div class="line">
                <span class="label">Individual {{ s?.specimen.individual ?? "" }}</span>
                <Button size="sm" @click="individual(-1)">Previous</Button>
                <Button size="sm" @click="individual(1)">Next</Button>
            </div>
        </Section>
        <Section title="Places">
            <div class="places">
                <Button v-for="p in FLORA_PLACES" :key="p.id" size="sm" @click="go(p.id)">{{ p.title }}</Button>
            </div>
        </Section>
        <Section title="Climate">
            <Slider v-model="site.heat" label="Heat" :min="-1" :max="1" :step="0.05" :format="signed" @change="send" />
            <Slider v-model="site.wet" label="Rain" :min="-1" :max="1" :step="0.05" :format="signed" @change="send" />
            <Slider v-model="site.season" label="Winter rain … summer rain" :min="-1" :max="1" :step="0.05" :format="signed" @change="send" />
            <Slider v-model="site.light" label="Light under what's above" :min="0" :max="1" :step="0.05" :format="share" @change="send" />
            <Slider v-model="site.wind" label="Wind" :min="0" :max="1" :step="0.05" :format="share" @change="send" />
        </Section>
        <Section title="Ground">
            <Slider v-model="site.fertility" label="Fertility" :min="0" :max="1" :step="0.05" :format="share" @change="send" />
            <Slider v-model="site.sand" label="Sand" :min="0" :max="1" :step="0.05" :format="share" @change="send" />
            <Slider v-model="site.clay" label="Clay" :min="0" :max="1" :step="0.05" :format="share" @change="send" />
            <Slider v-model="site.stones" label="Stones" :min="0" :max="1" :step="0.05" :format="share" @change="send" />
            <Slider v-model="site.depth" label="Soil depth" :min="0" :max="8" :step="1" :format="(v: number) => `${v} m`" @change="send" />
            <Slider v-model="site.slope" label="Slope" :min="0" :max="2" :step="0.1" :format="signed" @change="send" />
            <Slider v-model="site.upset" label="Fresh ground" :min="0" :max="1" :step="0.05" :format="share" @change="send" />
            <Toggle v-model="site.bank" label="Beside water" @update:model-value="send" />
        </Section>
    </div>
</template>

<style scoped>
.site { display: flex; flex-direction: column; gap: 16px; min-width: 0; }
.line { display: flex; align-items: center; gap: 6px; }
.label { flex: 1; color: var(--ink-dim); font-size: 0.8rem; }
.places { display: flex; flex-wrap: wrap; gap: 4px; }
.dead { margin: 0; color: var(--danger); font-size: 0.8rem; }
</style>
