import { ref, shallowRef, watch } from "vue"
import type { BridgeHandle, Herb, HerbgenState, HerbLayout } from "../../bridge"

/**
 * The herbgen lab's side of the page (bridge/herbgen.ts): the table as the engine last said, the herb being worked
 * on (the page's own draft, painted a moment after each change), and the moves. `state` is null till the engine
 * answers; a refused move leaves its reason in `problem`.
 */
export type Shown = { width: number; height: number; url: string }
export type Painted = { stages: (Shown & { phase: string; quarters: number })[]; produce: Shown; seed: Shown }

export function Herbgen(opts: { bridge: BridgeHandle }) {
    const state = shallowRef<HerbgenState | null>(null)
    const draft = ref<Herb | null>(null)
    const painted = shallowRef<Painted | null>(null)
    const layout = ref<HerbLayout>("single")
    const stage = ref(-1)
    const problem = ref<string | null>(null)
    const saved = ref<string | null>(null)

    async function act<T>(run: () => Promise<T>): Promise<T | null> {
        try {
            const out = await run()
            problem.value = null
            return out
        } catch (error) {
            problem.value = error instanceof Error ? error.message : String(error)
            return null
        }
    }
    async function load() {
        const s = await act(() => opts.bridge.send("herbgen.state", {}))
        if (!s) return
        state.value = s
        const first = s.herbs[0]
        if (!draft.value && first) await open(first.id)
    }
    async function open(id: string) {
        const herb = await act(() => opts.bridge.send("herbgen.open", { id: id }))
        if (herb) { draft.value = structuredClone(herb); stage.value = -1; saved.value = null }
    }

    let pending: ReturnType<typeof setTimeout> | undefined
    async function paint() {
        const herb = draft.value
        if (!herb) return
        const p = await act(() => opts.bridge.send("herbgen.paint", { herb: herb }))
        if (!p) return
        painted.value = { stages: p.stages.map((s) => ({ ...shown(s), phase: s.phase, quarters: s.quarters })), produce: shown(p.produce), seed: shown(p.seed) }
        await act(() => opts.bridge.send("herbgen.show", { herb: herb, layout: layout.value, stage: stage.value }))
    }
    watch([draft, layout, stage], () => {
        clearTimeout(pending)
        pending = setTimeout(paint, 60)
    }, { deep: true })

    async function save() {
        const herb = draft.value
        if (!herb) return
        const s = await act(() => opts.bridge.send("herbgen.save", { herb: herb }))
        if (s) { state.value = s; saved.value = herb.id }
    }

    load()
    return {
        state: state, draft: draft, painted: painted, layout: layout, stage: stage, problem: problem, saved: saved,
        open: open, save: save,
        another: () => { if (draft.value) draft.value.variant = (Number(draft.value.variant ?? 0) + 1) % 100 },
    }
}
export type HerbgenHandle = ReturnType<typeof Herbgen>

// A picture's bytes as an image the page can show
function shown(p: { width: number; height: number; rgba: string }): Shown {
    const bytes = Uint8ClampedArray.from(atob(p.rgba), (c) => c.charCodeAt(0))
    const canvas = document.createElement("canvas")
    canvas.width = p.width
    canvas.height = p.height
    canvas.getContext("2d")!.putImageData(new ImageData(bytes, p.width, p.height), 0, 0)
    return { width: p.width, height: p.height, url: canvas.toDataURL() }
}
