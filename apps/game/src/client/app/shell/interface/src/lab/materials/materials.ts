import { ref, shallowRef, watch } from "vue"
import type { BridgeHandle, MaterialsDef, MaterialsPlace, MaterialsState, MaterialsStyle } from "../../bridge"

/**
 * The materials lab's side of the page (bridge/materials.ts): the tables as the engine last said, the material
 * being worked on (the page's own draft, painted as it changes), and the moves. `state` is null till the engine
 * answers; a refused move or paint leaves its reason in `problem`.
 */
export type Painted = { width: number; height: number; url: string }
/** A block's three faces as a cube shows them */
export type Cube = { top: Painted; south: Painted; east: Painted }

export function Materials(opts: { bridge: BridgeHandle }) {
    const state = shallowRef<MaterialsState | null>(null)
    const draft = ref<MaterialsDef | null>(null)
    const style = ref<MaterialsStyle | null>(null)
    const seed = ref(1)
    const small = shallowRef<Painted | null>(null) // as the game draws it
    const large = shallowRef<Painted | null>(null) // the same, at four times the pixels
    const wall = shallowRef<Painted | null>(null)  // blocks side by side, each where it stands
    const cube = shallowRef<Cube | null>(null)
    const problem = ref<string | null>(null)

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
        const s = await act(() => opts.bridge.send("materials.state", {}))
        if (!s) return
        state.value = s
        if (!style.value) style.value = { ...s.style }
        const first = s.entries[0]
        if (!draft.value && first) await open(first.id)
    }
    async function open(id: string) {
        const kept = state.value?.candidates.find((c) => c.id === id)
        const def = kept ?? await act(() => opts.bridge.send("materials.open", { id: id }))
        if (def) draft.value = structuredClone(def)
    }
    async function move(run: () => Promise<MaterialsState>) {
        const s = await act(run)
        if (s) state.value = s
        return s !== null
    }

    // painted a moment after the last change: the game's size, and a big one to see the grains by
    let pending: ReturnType<typeof setTimeout> | undefined
    async function paint() {
        const material = draft.value, look = style.value
        if (!material || !look) return
        const at = async (size: number, place?: MaterialsPlace) => {
            const tile = await opts.bridge.send("materials.paint", { material: material, style: look, seed: seed.value, size: size, samples: 2, place: place })
            return { width: tile.size, height: tile.size, url: toUrl(tile.size, tile.size, tile.rgba) }
        }
        const face = (f: MaterialsPlace["face"]) => at(16, { x: 0, y: 0, z: 0, face: f })
        const all = await act(async () => {
            const w = await opts.bridge.send("materials.wall", { material: material, style: look, seed: seed.value, size: 16, samples: 2, cols: 8, rows: 4 })
            return {
                small: await at(16), large: await at(64), wall: { width: w.width, height: w.height, url: toUrl(w.width, w.height, w.rgba) },
                cube: { top: await face("top"), south: await face("south"), east: await face("east") },
            }
        })
        if (all) { small.value = all.small; large.value = all.large; wall.value = all.wall; cube.value = all.cube }
    }
    watch([draft, style, seed], () => {
        clearTimeout(pending)
        pending = setTimeout(paint, 60)
    }, { deep: true })

    load()
    return {
        state: state, draft: draft, style: style, seed: seed, small: small, large: large, wall: wall, cube: cube, problem: problem,
        open: open,
        keep: () => draft.value && move(() => opts.bridge.send("materials.keep", { material: draft.value! })),
        unkeep: (id: string) => move(() => opts.bridge.send("materials.unkeep", { id: id })),
        save: () => draft.value && move(() => opts.bridge.send("materials.save", { material: draft.value! })),
        saveStyle: () => style.value && move(() => opts.bridge.send("materials.style", { style: style.value! })),
        resetStyle: () => { if (state.value) style.value = { ...state.value.style } },
    }
}
export type MaterialsHandle = ReturnType<typeof Materials>

// A tile's bytes as an image the page can show and repeat
function toUrl(width: number, height: number, rgba: string): string {
    const bytes = Uint8ClampedArray.from(atob(rgba), (c) => c.charCodeAt(0))
    const canvas = document.createElement("canvas")
    canvas.width = width
    canvas.height = height
    canvas.getContext("2d")!.putImageData(new ImageData(bytes, width, height), 0, 0)
    return canvas.toDataURL()
}
