import { onBeforeUnmount, ref } from "vue"
import type { BridgeHandle, LabKnobs, Loading } from "../bridge"

/**
 * A lab's side of the page (bridge/lab.ts): the knobs as the engine last said, and the verbs that
 * change them. Nothing is assumed: `knobs` is null till the engine answers, and a change shows once
 * it's answered. `tier` is what the last change made again; `making`, how far the planet is from
 * shown (the planetarium's "making" event), null once it is.
 */
export function Lab(opts: { bridge: BridgeHandle }) {
    const knobs = ref<LabKnobs | null>(null)
    const problem = ref<string | null>(null)
    const tier = ref<string | null>(null)
    const saved = ref<string[] | null>(null)
    const making = ref<Loading | null>(null)

    const fail = (error: unknown) => { problem.value = error instanceof Error ? error.message : String(error) }
    const took = (k: LabKnobs) => { knobs.value = k; problem.value = null }
    const off = opts.bridge.on((message) => {
        if (message.kind === "planetarium" && message.event === "making") making.value = message.loading
    })
    onBeforeUnmount(() => { off() })

    async function set(name: string, value: string) {
        try {
            const answer = await opts.bridge.send("lab.set", { name: name, value: value })
            tier.value = answer.tier
            took(answer.knobs)
        } catch (error) { fail(error) }
    }
    async function reset(name?: string) {
        try { took(await opts.bridge.send("lab.reset", name === undefined ? {} : { name: name })) } catch (error) { fail(error) }
    }
    async function flip(showSaved: boolean) {
        try { took(await opts.bridge.send("lab.flip", { saved: showSaved })) } catch (error) { fail(error) }
    }
    async function save() {
        try {
            const answer = await opts.bridge.send("lab.save", {})
            saved.value = answer.changed
            took(answer.knobs)
        } catch (error) { fail(error) }
    }
    opts.bridge.send("lab.knobs", {}).then(took, fail)

    return { knobs: knobs, problem: problem, tier: tier, saved: saved, making: making, set: set, reset: reset, flip: flip, save: save }
}

export type LabHandle = ReturnType<typeof Lab>
