import { onBeforeUnmount, ref, shallowRef } from "vue"
import type { BridgeHandle, FaunagenFavourite, FaunagenFlying, FaunagenIntents, FaunagenState, FaunagenWalking } from "../../bridge"
import type { FaunagenSpecies, FaunagenSpeciesAnswer } from "../../bridge/faunagen"

/**
 * The faunagen lab's side of the page (bridge/faunagen.ts): the bench as the engine last said, how the main
 * creature is moving, the favourites, and the moves. Nothing is assumed: `state` is null till the engine answers,
 * and a move shows once it's answered.
 */
type Move = { [K in keyof FaunagenIntents]: FaunagenIntents[K]["response"] extends FaunagenState ? K : never }[keyof FaunagenIntents]
type Change = { [K in keyof FaunagenIntents]: FaunagenIntents[K]["response"] extends FaunagenSpeciesAnswer ? K : never }[keyof FaunagenIntents]

export function Faunagen(opts: { bridge: BridgeHandle }) {
    const state = shallowRef<FaunagenState | null>(null)
    const favourites = shallowRef<FaunagenFavourite[] | null>(null)
    const species = shallowRef<FaunagenSpecies[] | null>(null)
    const walking = shallowRef<FaunagenWalking | null>(null)
    const flying = shallowRef<FaunagenFlying | null>(null)
    const problem = ref<string | null>(null)
    const busy = ref(false)

    const fail = (error: unknown) => { problem.value = error instanceof Error ? error.message : String(error) }
    const listed = async () => {
        try { favourites.value = await opts.bridge.send("faunagen.favourites", {}) } catch (error) { fail(error) }
    }
    const off = opts.bridge.on((message) => {
        if (message.kind !== "faunagen") return
        if (message.event === "favourites") listed()
        else if (message.event === "species") change("faunagen.species", {})
        else if (message.event === "flying") {
            flying.value = { flying: message.flying, speed: message.speed, power: message.power, beat: message.beat, bank: message.bank }
            walking.value = null
        } else {
            walking.value = { gait: message.gait, speed: message.speed, froude: message.froude, stride: message.stride, cadence: message.cadence, down: message.down }
            flying.value = null
        }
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
    function move<K extends Move>(verb: K, request: FaunagenIntents[K]["request"]): Promise<void> {
        return queued(async () => { state.value = (await opts.bridge.send(verb, request as never)) as FaunagenState })
    }
    // a change to the game's creatures (sprint 177): the list, the bench and the favourites, as they now are
    function change<K extends Change>(verb: K, request: FaunagenIntents[K]["request"]): Promise<void> {
        return queued(async () => {
            const answer = (await opts.bridge.send(verb, request as never)) as FaunagenSpeciesAnswer
            species.value = answer.species
            state.value = answer.state
            favourites.value = answer.favourites
        })
    }
    async function favourite(note: string) {
        try {
            favourites.value = (await opts.bridge.send("faunagen.favourite", { note: note })).favourites
            problem.value = null
        } catch (error) { fail(error) }
    }
    async function note(id: string, text: string) {
        try { favourites.value = await opts.bridge.send("faunagen.note", { id: id, note: text }) } catch (error) { fail(error) }
    }
    async function remove(id: string) {
        try { favourites.value = await opts.bridge.send("faunagen.remove", { id: id }) } catch (error) { fail(error) }
    }
    const toGame = (id: string) => change("faunagen.toGame", { id: id })
    async function entry(id: string): Promise<string | null> {
        try { return (await opts.bridge.send("faunagen.entry", { id: id })).text } catch (error) { fail(error); return null }
    }

    opts.bridge.send("faunagen.state", {}).then((s) => { state.value = s }, fail)
    listed()
    change("faunagen.species", {})

    return { state: state, walking: walking, flying: flying, favourites: favourites, species: species, change: change, problem: problem, busy: busy, move: move, favourite: favourite, note: note, remove: remove, toGame: toGame, entry: entry }
}

export type FaunagenHandle = ReturnType<typeof Faunagen>
