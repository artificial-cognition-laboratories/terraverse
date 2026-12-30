import type { ChannelT } from "../channel"
import type { RunningT } from "../running"
import { Content, type ArtSource } from "./content"
import { Game } from "./game"
import type { ManifestMod } from "../../terra"
import type { Pieces } from "./game/ui"
import { Handlers } from "./handlers"
import { ModApi } from "./mod"
import { camera } from "./film"
import { Refused } from "./refused"

/** Api — what a mod's server half sees: content, shape, art, camera, game and Refused as globals, and its own `mod`. */
export function Api(opts: { channel: ChannelT; running: RunningT; mods: readonly ManifestMod[]; art: ArtSource; rules?: "on" | "off" }) {
    const handlers = Handlers({ running: opts.running, rules: opts.rules })
    const pieces = piecesOf(opts.mods)
    const content = Content({ running: opts.running, channel: opts.channel, art: opts.art, mods: opts.mods, pieces: pieces })
    const game = Game({ mods: opts.mods.map(m => m.name), channel: opts.channel, running: opts.running, handlers: handlers, sound: content.sound, track: content.track, substance: content.substance, lib: content.lib, scene: content.scene, shape: content.shapeOf, pieces: pieces, film: content.film })
    const mod = ModApi({ mods: opts.mods, channel: opts.channel })

    const globals = { content: content.api, shape: content.shape, art: content.art, game: game.api, camera: camera, Refused: Refused }

    return {
        globals: globals,
        /** Each bundle's `mod`, by name (installed as MOD_OF): its first line, so the bundle's code is that mod's from there. */
        modOf: (name: string) => {
            opts.running.enter(name)
            return mod.of(name)
        },
        seal: content.seal,
        /** The content declared: the things and scenes (terra view draws the scenes, outside any world). */
        content: content,
        step: game.step,
        /** Shots through a player's camera: what terra film films with. */
        stage: game.stage,
    }
}

export type ApiT = ReturnType<typeof Api>

/** Every mod's own view pieces (its manifest's view), by name. */
function piecesOf(mods: readonly ManifestMod[]): Pieces {
    return new Map(mods.flatMap(m => (m.view?.pieces ?? []).map(p => [p.name, p.kind] as const)))
}
