import { shallowRef } from "vue"
import type { FigureInspector, InspectorState, InspectValue, MotionInspector, PreviewInspector, PreviewOrbit, PreviewShows, SceneRect } from "../../bridge/index.ts"

/**
 * The Body tab's data, from the same descriptions as the World tab's: the moves the figure plays (bridge/motion.h),
 * the viewer playing one of them (bridge/motion_preview.h), all session long, and your figure as it was last
 * posed (only in a world). Every change is the engine's: nothing here moves until it says so.
 */
export function BodyStore(opts: { act: (name: string, control: string, value: InspectValue) => Promise<unknown> }) {
    const motion = shallowRef<MotionInspector | null>(null)
    const preview = shallowRef<PreviewInspector | null>(null)
    const figure = shallowRef<FigureInspector | null>(null)

    function described(incoming: Record<string, InspectorState>) {
        const m = incoming["motion"]
        const p = incoming["preview"]
        const f = incoming["figure"]
        motion.value = m && m.tab === "body" && "roles" in m ? m : null
        preview.value = p && p.tab === "body" && "orbit" in p ? p : null
        figure.value = f && f.tab === "body" && "shown" in f ? f : null
    }
    const moves = (control: string, value: InspectValue) => opts.act("motion", control, value)
    const view = (control: string, value: InspectValue) => opts.act("preview", control, value)
    return {
        motion: motion, preview: preview, figure: figure, described: described,
        choose: (role: string, variant: string) => moves("choose", `${role}/${variant}`),
        discard: (role: string, variant: string) => moves("discard", `${role}/${variant}`),
        place: (rect: SceneRect | null) => view("rect", rect),
        play: (role: string, variant: string, ghost: string | null) => view("play", { role: role, variant: variant, ghost: ghost }),
        pace: (legs: number) => view("pace", legs),
        speed: (times: number) => view("speed", times),
        hold: (held: boolean) => view("hold", held),
        orbit: (orbit: PreviewOrbit) => view("orbit", orbit),
        shows: (shows: PreviewShows) => view("shows", shows),
    }
}

export type BodyStoreHandle = ReturnType<typeof BodyStore>
