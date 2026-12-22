import { onBeforeUnmount, ref, shallowRef } from "vue"
import type { BridgeHandle, SoundIntents, SoundState, SoundHeard } from "../../bridge"

/**
 * The sound lab's side of the page (bridge/sound.ts): the lab as the engine last said, what's heard,
 * and the moves. Nothing is assumed: `state` is null till the engine answers, and a move shows once it's
 * answered. A refused move leaves its reason in `problem`.
 */
type Move = { [K in keyof SoundIntents]: SoundIntents[K]["response"] extends SoundState ? K : never }[keyof SoundIntents]

export function Sound(opts: { bridge: BridgeHandle }) {
    const state = shallowRef<SoundState | null>(null)
    const heard = shallowRef<SoundHeard | null>(null)
    const problem = ref<string | null>(null)

    const off = opts.bridge.on((message) => {
        if (message.kind !== "sound") return
        const { kind: _, ...rest } = message
        heard.value = rest
    })
    onBeforeUnmount(() => { off() })

    // one move at a time, in the order made: each answered with the whole lab
    let queue: Promise<unknown> = Promise.resolve()
    function move<K extends Move>(verb: K, request: SoundIntents[K]["request"]): Promise<boolean> {
        const next = queue.then(async () => {
            try {
                state.value = (await opts.bridge.send(verb, request as never)) as SoundState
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

    move("sound.state", {})
    return { state: state, heard: heard, problem: problem, move: move }
}
export type SoundHandle = ReturnType<typeof Sound>
