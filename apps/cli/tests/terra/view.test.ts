import { describe, expect, test } from "bun:test"
import { mkdtempSync, mkdirSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname } from "node:path"
import { View } from "../../src/terra/project/server/build/view"
import type { Mod } from "../../src/terra/project/types"

function mod(files: Record<string, string>): { mod: Mod; out: string } {
    const root = mkdtempSync(`${tmpdir()}/view-`)
    for (const [path, text] of Object.entries(files)) {
        mkdirSync(dirname(`${root}/${path}`), { recursive: true })
        writeFileSync(`${root}/${path}`, text)
    }
    const out = `${root}/.out`
    mkdirSync(out)
    return { mod: { name: "@t/horde", prefix: "horde", version: "1.0.0", root: root, title: "Horde", local: true, settings: {}, needs: [] }, out: out }
}

const SHOP = `<script setup lang="ts">
import { computed } from "vue"
const props = defineProps<{ points: number }>()
defineEmits<{ buy: [item: string] }>()
const label = computed((): string => \`\${props.points} pts\`)
</script>
<template><Panel title="Shop"><Button @click="$emit('buy', 'shotgun')">{{ label }}</Button></Panel></template>
<style scoped>.x { color: red }</style>
`

describe("a mod's view/", () => {
    test("none is null", async () => {
        const { mod: m, out } = mod({ "server/main.ts": "" })
        expect(await View({ out: () => out }).run(m)).toBeNull()
    })

    test("panels and HUD pieces, one bundle, Vue left to the game", async () => {
        const { mod: m, out } = mod({ "view/shop.vue": SHOP, "view/hud/round.vue": `<template><Readout :items="[]" /></template>` })
        const built = await View({ out: () => out }).run(m)
        expect(built?.pieces).toEqual([{ name: "horde:shop", kind: "panel" }, { name: "horde:round", kind: "hud" }])
        expect(built?.css).toBe(true)
        expect(built?.hash).toMatch(/^[0-9a-f]{16}$/)
        const js = await Bun.file(`${out}/view.js`).text()
        expect(js).toContain("globalThis.__terraVue")
        expect(js).not.toContain("createRenderer")   // Vue itself isn't in it
        expect(await Bun.file(`${out}/view.css`).text()).toContain("[data-v-")
    })

    test("a broken piece names its file", async () => {
        const { mod: m, out } = mod({ "view/shop.vue": `<template><div></template>` })
        await expect(View({ out: () => out }).run(m)).rejects.toThrow(/view[\\/]shop\.vue/)
    })

    test("a piece can't reach the server half", async () => {
        const { mod: m, out } = mod({ "server/points.ts": "export const x = 1", "view/shop.vue": `<script setup lang="ts">import { x } from "../server/points"</script><template>{{ x }}</template>` })
        await expect(View({ out: () => out }).run(m)).rejects.toThrow(/imports from server/)
    })

    test("a name that isn't one", async () => {
        const { mod: m, out } = mod({ "view/Shop.vue": `<template><div /></template>` })
        await expect(View({ out: () => out }).run(m)).rejects.toThrow(/lower case/)
    })

    test("its pieces' types: a HUD piece's props, a panel's props and events, and what they declare", async () => {
        const shop = `<script setup lang="ts">
type Item = { name: string; cost: number }
const props = withDefaults(defineProps<{ items: Item[]; points: number }>(), {})
defineEmits<{ buy: [item: string] }>()
</script>
<template><div /></template>`
        const { mod: m, out } = mod({ "view/shop.vue": shop, "view/hud/points.vue": `<script setup lang="ts">defineProps<{ points: number }>()</script><template><b /></template>` })
        const text = await View({ out: () => out }).types(m)
        expect(text).toContain("type Item = { name: string; cost: number }")
        expect(text).toContain('"horde:points": TerraView_horde_points.Props')
        expect(text).toContain('"horde:shop": { props: TerraView_horde_shop.Props; events: TerraView_horde_shop.Events }')
        expect(text).toContain("type Props = { items: Item[]; points: number }")
        expect(text).toContain("type Events = { buy: [item: string] }")
    })
})
