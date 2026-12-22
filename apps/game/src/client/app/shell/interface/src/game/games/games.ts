import { ref } from "vue"
import { BridgeError, type BridgeHandle } from "../../bridge/index.ts"
import type { GameStoreHandle } from "../store.ts"

/**
 * Playing a game the install ships (shell/bridge/games.h), from wherever the page is: from the
 * menu at once; from inside a world, that world is left (saved as ever) and the menu plays the
 * game as it opens (store.hop, menu/MainMenu.vue). One at a time: `starting` names it, and an
 * expected no lands in `problem` for the page to show; anything else throws.
 */
export function Games(opts: { bridge: BridgeHandle; store: GameStoreHandle }) {
    const starting = ref<string | null>(null)
    const problem = ref<string | null>(null)

    async function play(name: string) {
        if (starting.value !== null) return
        starting.value = name
        problem.value = null
        try {
            if (opts.store.mode === "game") {
                opts.store.hop = { game: name }
                await opts.bridge.send("game.leave", {})
            } else {
                await opts.bridge.send("games.play", { name: name })
            }
        } catch (e) {
            opts.store.hop = null
            if (!(e instanceof BridgeError) || !e.refused) throw e
            problem.value = e.message
        } finally {
            starting.value = null
        }
    }

    return {
        starting: starting,
        problem: problem,
        play: play,
    }
}

export type GamesHandle = ReturnType<typeof Games>
