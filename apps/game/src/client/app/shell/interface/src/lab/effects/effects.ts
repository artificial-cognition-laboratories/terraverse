import { onBeforeUnmount, ref, shallowRef } from "vue"
import type { BridgeHandle, EffectsIntents, EffectsState, EffectsStats } from "../../bridge"

/**
 * The effects lab's side of the page (bridge/effects.ts): the lab as the engine last said, how the effects are
 * going, and the moves. Nothing is assumed: `state` is null till the engine answers, and a move shows once it's
 * answered. A refused move leaves its reason in `problem`.
 */
type Move = { [K in keyof EffectsIntents]: EffectsIntents[K]["response"] extends EffectsState ? K : never }[keyof EffectsIntents]

export function Effects(opts: { bridge: BridgeHandle }) {
    const state = shallowRef<EffectsState | null>(null)
    const stats = shallowRef<EffectsStats | null>(null)
    const problem = ref<string | null>(null)

    const off = opts.bridge.on((message) => {
        if (message.kind !== "effects") return
        const { kind: _, ...rest } = message
        stats.value = rest
    })
    onBeforeUnmount(() => { off() })

    // one move at a time, in the order made: each answered with the whole lab
    let queue: Promise<unknown> = Promise.resolve()
    function move<K extends Move>(verb: K, request: EffectsIntents[K]["request"]): Promise<boolean> {
        const next = queue.then(async () => {
            try {
                state.value = (await opts.bridge.send(verb, request as never)) as EffectsState
                problem.value = null
                return true
            } catch (error) {
                problem.value = error instanceof Error ? error.message : String(error)
                return false
            }
        })
        queue = next
        return next
    }

    move("effects.state", {})
    return { state: state, stats: stats, problem: problem, move: move }
}
export type EffectsHandle = ReturnType<typeof Effects>
