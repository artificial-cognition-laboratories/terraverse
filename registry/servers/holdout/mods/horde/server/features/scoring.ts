// What the horde pays (sprint 186): a hit, a kill, more for one whose last wound was to the head.
import type { MatchT } from "../match"
import { RULES } from "../rules"
import type { PointsT } from "../shop/points"

export function Scoring(opts: { match: MatchT; points: PointsT }) {
    const head = new Set<number>()
    const ours = (body: Body) => opts.match.horde?.ours(body) ?? false
    return {
        /** The yard's world: its bodies watched from now. */
        watch(world: World): void {
            world.bodies.on("hurt", e => {
                if (!ours(e.body)) return
                if (e.part === "head") head.add(e.body.id)
                else head.delete(e.body.id)
                if (e.player && e.hp > 0) opts.points.add(e.player, RULES.pay.hit)
            })
            world.bodies.on("died", e => {
                const horde = opts.match.horde
                if (!horde?.died(e.body)) return
                opts.match.killed()
                console.log(`a kill${e.player ? ` by ${e.player.name}` : ""}: ${horde.left} left`)
                if (e.player) opts.points.add(e.player, head.has(e.body.id) ? RULES.pay.headshot : RULES.pay.kill)
                head.delete(e.body.id)
            })
        },
    }
}

export type ScoringT = ReturnType<typeof Scoring>
