// Coming and going (sprint 186): the first to come decides where the yard stands, kept from then on; later ones
// join the match running. Everyone dead at once is the end of it.
import type { MatchT } from "../match"
import type { ScoringT } from "./scoring"

export function Joining(opts: { match: MatchT; scoring: ScoringT }) {
    game.players.on("join", async player => {
        player.tell(`Hold out, ${player.name}.`)
        if (opts.match.running) return opts.match.joined(player)
        const kept = await mod.store.get("yard")
        const world = kept ? game.worlds.get(kept.world) : player.world
        const [sx, , sz] = world.spawn
        const at: Vec3 = kept?.at ?? [Math.round(sx) - 12, world.ground(Math.round(sx), Math.round(sz)), Math.round(sz) - 8]
        if (!kept) await mod.store.set("yard", { world: world.name, at: at })
        opts.scoring.watch(world)
        await opts.match.found(world, at)
    })
    game.players.on("died", () => {
        if (opts.match.horde && opts.match.living().length === 0) opts.match.end()
    })
}
