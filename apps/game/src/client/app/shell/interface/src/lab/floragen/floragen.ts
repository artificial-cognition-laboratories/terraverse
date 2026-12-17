import { onBeforeUnmount, ref, shallowRef } from "vue"
import type { BridgeHandle, FloragenFavourite, FloragenIntents, FloragenState } from "../../bridge"
import type { FloragenDrawn, FloragenSpecies, FloragenSpeciesAnswer } from "../../bridge/floragen"

/**
 * The floragen lab's side of the page (bridge/floragen.ts): the bench as the engine last said, the favourites,
 * and the moves. Nothing is assumed: `state` is null till the engine answers, and a move shows once it's answered.
 */
type Move = { [K in keyof FloragenIntents]: FloragenIntents[K]["response"] extends FloragenState ? K : never }[keyof FloragenIntents]
type Change = { [K in keyof FloragenIntents]: FloragenIntents[K]["response"] extends FloragenSpeciesAnswer ? K : never }[keyof FloragenIntents]

export function Floragen(opts: { bridge: BridgeHandle }) {
    const state = shallowRef<FloragenState | null>(null)
    const favourites = shallowRef<FloragenFavourite[] | null>(null)
    const species = shallowRef<FloragenSpecies[] | null>(null)
    const problem = ref<string | null>(null)
    const busy = ref(false)
    const drawn = shallowRef<FloragenDrawn | null>(null)

    const fail = (error: unknown) => { problem.value = error instanceof Error ? error.message : String(error) }
    const listed = async () => {
        try { favourites.value = await opts.bridge.send("floragen.favourites", {}) } catch (error) { fail(error) }
    }
    const off = opts.bridge.on((message) => {
        if (message.kind !== "floragen") return
        if (message.event === "favourites") listed()
        else if (message.event === "species") change("floragen.species", {})
        else drawn.value = { quads: message.quads, leaves: message.leaves, grain: message.grain, huge: message.huge }
    })
    onBeforeUnmount(() => { off() })

    // one move at a time, in the order made: each answered with the whole bench
    let queue: Promise<unknown> = Promise.resolve()
    function queued(run: () => Promise<void>): Promise<void> {
        const next = queue.then(async () => {
            busy.value = true
            try {
                await run()
                problem.value = null
            } catch (error) { fail(error) } finally { busy.value = false }
        })
        queue = next
        return next
    }
    function move<K extends Move>(verb: K, request: FloragenIntents[K]["request"]): Promise<void> {
        return queued(async () => { state.value = (await opts.bridge.send(verb, request as never)) as FloragenState })
    }
    // a change to the game's species (sprint 178): the list, the bench and the favourites, as they now are
    function change<K extends Change>(verb: K, request: FloragenIntents[K]["request"]): Promise<void> {
        return queued(async () => {
            const answer = (await opts.bridge.send(verb, request as never)) as FloragenSpeciesAnswer
            species.value = answer.species
            state.value = answer.state
            favourites.value = answer.favourites
        })
    }
    async function favourite(note: string) {
        try {
            favourites.value = (await opts.bridge.send("floragen.favourite", { note: note })).favourites
            problem.value = null
        } catch (error) { fail(error) }
    }
    async function note(id: string, text: string) {
        try { favourites.value = await opts.bridge.send("floragen.note", { id: id, note: text }) } catch (error) { fail(error) }
    }
    async function remove(id: string) {
        try { favourites.value = await opts.bridge.send("floragen.remove", { id: id }) } catch (error) { fail(error) }
    }
    const toGame = (id: string) => change("floragen.toGame", { id: id })
    async function entry(id: string): Promise<string | null> {
        try { return (await opts.bridge.send("floragen.entry", { id: id })).text } catch (error) { fail(error); return null }
    }

    opts.bridge.send("floragen.state", {}).then((s) => { state.value = s }, fail)
    listed()
    change("floragen.species", {})

    return { state: state, drawn: drawn, favourites: favourites, species: species, change: change, problem: problem, busy: busy, move: move, favourite: favourite, note: note, remove: remove, toGame: toGame, entry: entry }
}

export type FloragenHandle = ReturnType<typeof Floragen>
