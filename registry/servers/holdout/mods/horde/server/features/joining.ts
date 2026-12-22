// Coming and going (sprint 186): the first to come decides where the arena stands, kept from then on; later ones
// join the match running. Everyone dead at once is the end of it.
import type { MatchT } from "../match"
import type { ScoringT } from "./scoring"

export function Joining(opts: { match: MatchT; scoring: ScoringT }) {
    game.players.on("join", async player => {
        player.tell(`Hold out, ${player.name}.`)
        if (opts.match.running) return opts.match.joined(player)
        const kept = await mod.store.get("arena")
        const world = kept ? game.worlds.get(kept.world) : player.world
        const [sx, , sz] = world.spawn
        // the arena's start at the spawn, on the ground there
        const at: Vec3 = kept?.at ?? [Math.round(sx), world.ground(Math.round(sx), Math.round(sz)), Math.round(sz)]
        if (!kept) await mod.store.set("arena", { world: world.name, at: at })
        opts.scoring.watch(world)
        await opts.match.found(world, at)
    })
    game.players.on("died", () => {
        if (opts.match.horde && opts.match.living().length === 0) opts.match.end()
    })
}
