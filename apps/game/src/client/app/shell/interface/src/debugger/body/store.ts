import { shallowRef } from "vue"
import type { FigureInspector, InspectorState, MotionInspector } from "../../bridge/index.ts"

/**
 * The Body tab's data, from the same descriptions as the World tab's: the moves the figure plays
 * (bridge/motion.h, all session long) and your figure as it was last posed (only in a world).
 * Choosing a variant, making it the default, keeping or rejecting a candidate is the engine's: nothing changes here until it says so.
 */
export function BodyStore(opts: { act: (name: string, control: string, value: string) => Promise<unknown> }) {
    const motion = shallowRef<MotionInspector | null>(null)
    const figure = shallowRef<FigureInspector | null>(null)

    function described(incoming: Record<string, InspectorState>) {
        const m = incoming["motion"]
        const f = incoming["figure"]
        motion.value = m && m.tab === "body" && "roles" in m ? m : null
        figure.value = f && f.tab === "body" && "shown" in f ? f : null
    }
    const choose = (role: string, variant: string) => opts.act("motion", "choose", `${role}/${variant}`)
    const makeDefault = (role: string) => opts.act("motion", "default", role)
    const keep = (role: string, variant: string) => opts.act("motion", "keep", `${role}/${variant}`)
    const reject = (role: string, variant: string) => opts.act("motion", "reject", `${role}/${variant}`)
    return { motion: motion, figure: figure, described: described, choose: choose, makeDefault: makeDefault, keep: keep, reject: reject }
}

export type BodyStoreHandle = ReturnType<typeof BodyStore>
