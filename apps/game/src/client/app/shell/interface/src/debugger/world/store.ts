import { shallowRef } from "vue"
import type { InspectorState, WorldInspector } from "../../bridge/index.ts"

/**
 * The World tab's data: the game's inspected systems as last described, a few
 * times a second (none outside a world), and using one of their controls. Only
 * the World tab's own: the Body tab's are its store's (body/store.ts).
 */
export function WorldStore(opts: { act: (name: string, control: string, value: string | boolean | null) => Promise<unknown> }) {
    const inspectors = shallowRef<Record<string, WorldInspector>>({})

    function described(incoming: Record<string, InspectorState>) {
        const mine: Record<string, WorldInspector> = {}
        for (const [name, state] of Object.entries(incoming)) if (state.tab === "world") mine[name] = state
        inspectors.value = mine
    }
    return { inspectors: inspectors, described: described, act: opts.act }
}

export type WorldStoreHandle = ReturnType<typeof WorldStore>
