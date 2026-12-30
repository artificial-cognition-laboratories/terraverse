import { err } from "../../../errors"
import type { FilmDef, SetT, StageT } from "../film"
import { checks } from "../checks"
import type { Player } from "./players"

/** Where a cutscene's set is: a scene that's placed, or its origin. Default: where the player stands. */
type PlayE = { scene?: { readonly origin: unknown; point(name: string): readonly [number, number, number] }; at?: unknown }

/**
 * PlayerCamera — a film's shots played live through a player's camera (`player.camera`): a cutscene. Their body
 * stays where it is; a jump skips it.
 */
export function PlayerCamera(opts: { player: () => Player; stage: StageT; film: (name: string) => FilmDef }) {
    let playing = 0

    /** One shot of a film, or the whole of it as it's cut (its dissolves as plain cuts). Resolves once it's over. */
    async function play(name: unknown, shot?: unknown, e?: PlayE): Promise<{ readonly skipped: boolean }> {
        const film = opts.film(String(name))
        const player = opts.player()
        const shots = shot === undefined || shot === null ? film.cut.map(c => c.shot) : [String(shot)]
        const at = setOf(player, e)
        const mine = ++playing
        for (const s of shots) {
            const { skipped } = await opts.stage.shoot({ player: player, film: film, shot: s, set: at })
            if (skipped || mine !== playing) return Object.freeze({ skipped: true })
        }
        return Object.freeze({ skipped: false })
    }

    function setOf(player: Player, e?: PlayE): SetT {
        if (e?.scene !== undefined && typeof e.scene?.point !== "function") throw err("ARGUMENT_INVALID", { detail: "a cutscene's scene is a placed one: world.scenes.place(name, at)" })
        const world = player.world
        if (e?.at !== undefined) return { world: world, origin: checks.vec3(e.at), scene: e.scene ?? null }
        if (e?.scene) return { world: world, origin: checks.vec3(e.scene.origin), scene: e.scene }
        const [x, y, z] = player.position
        return { world: world, origin: [Math.floor(x), Math.floor(y), Math.floor(z)], scene: null }
    }

    return Object.freeze({
        play: play,
        /** Theirs again, now. */
        stop(): void {
            playing++
            opts.stage.stop(opts.player().name)
        },
    })
}

export type PlayerCameraT = ReturnType<typeof PlayerCamera>
