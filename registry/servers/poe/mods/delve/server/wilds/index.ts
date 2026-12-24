// The wilds (sprint 195): what's hunted round the town, meaner the further out. Every few seconds each player out
// past the town's safe ground is looked about: too few of ours near them for the ring they're in, and one more
// stands a little way off and comes for them. Ours too far from everyone are taken away. Each kill pays its kind's
// XP and coin to the player who made it.
import { RULES, type Ring } from "../rules"
import type { PayT } from "../build"

const W = RULES.wilds
type Kind = Ring["kinds"][number]

export function Wilds(opts: { world: World; middle: Vec3; pay: PayT }) {
    const ours = new Map<number, { body: Body; kind: Kind }>()

    const out = (p: Vec3) => Math.hypot(p[0] - opts.middle[0], p[2] - opts.middle[2])
    const ringAt = (p: Vec3): Ring | null => {
        const d = out(p)
        let found: Ring | null = null
        for (const r of W.rings) if (d >= r.from) found = r
        return found
    }
    const near = (p: Vec3, q: Vec3) => Math.hypot(p[0] - q[0], p[2] - q[2])
    const living = () => game.players.list().filter(p => p.hp > 0 && p.world.name === opts.world.name)

    function pick(ring: Ring): Kind {
        const total = ring.kinds.reduce((n, k) => n + k.weight, 0)
        let roll = Math.random() * total
        for (const k of ring.kinds) if ((roll -= k.weight) < 0) return k
        return ring.kinds[ring.kinds.length - 1]!
    }

    const where = new Map<string, string | null>() // by player: the ring they were last in
    function lookAbout(player: Player): void {
        const ring = ringAt(player.position)
        if (where.get(player.name) !== (ring?.name ?? null)) {
            where.set(player.name, ring?.name ?? null)
            player.ui.toast(ring ? `You enter ${ring.name}` : "You're back on the town's ground", { seconds: 3 })
        }
        if (!ring) return
        const about = [...ours.values()].filter(o => o.body.alive && near(o.body.position, player.position) < W.far + 10).length
        if (about >= ring.atOnce) return
        const angle = Math.random() * Math.PI * 2
        const d = W.near + Math.random() * (W.far - W.near)
        const x = Math.round(player.position[0] + Math.cos(angle) * d)
        const z = Math.round(player.position[2] + Math.sin(angle) * d)
        // never on the town's safe ground, nor past the disc's edge (no ground there: ground() refuses it)
        if (Math.hypot(x - opts.middle[0], z - opts.middle[2]) < RULES.town.safe) return
        let ground: number
        try {
            ground = opts.world.ground(x, z)
        } catch (e) {
            // past the edge, or not made yet: the next look picks another spot; anything else is a bug
            const code = (e as { code?: string }).code
            if (code === "WRONG_WORLD" || code === "NOT_MADE") return
            throw e
        }
        const at: Vec3 = [x, ground + 1, z]
        const kind = pick(ringAt(at) ?? ring)
        let body: Body
        try {
            body = opts.world.bodies.spawn(kind.species, at)
        } catch (e) {
            // the land there isn't made yet, or it's full: try again next look
            console.log(`delve: nothing could stand at ${at.join(", ")}: ${(e as Error).message}`)
            return
        }
        ours.set(body.id, { body: body, kind: kind })
        body.chase(player)
    }

    function tidy(): void {
        const players = living()
        for (const [id, o] of ours) {
            if (!o.body.alive) { ours.delete(id); continue }
            let best: Player | null = null, d = Infinity
            for (const p of players) {
                const e = near(p.position, o.body.position)
                if (e < d) { d = e; best = p }
            }
            if (!best || d > W.gone) { o.body.remove(); ours.delete(id); continue }
            // the town's safe: one that follows a hero in gives up
            if (out(best.position) < RULES.town.safe) o.body.free()
            else o.body.chase(best)
        }
    }

    opts.world.bodies.on("died", e => {
        const o = ours.get(e.body.id)
        if (!o) return
        ours.delete(e.body.id)
        if (!e.player) return
        const [lo, hi] = o.kind.coins
        const coins = lo + Math.floor(Math.random() * (hi - lo + 1))
        void opts.pay.pay(e.player, { xp: o.kind.xp, coins: coins })
    })

    game.time.every({ seconds: W.every }, () => { for (const p of living()) lookAbout(p) })
    game.time.every({ seconds: W.retarget }, tidy)

    return {
        /** The ring a place is in, by name; null on the town's ground. */
        ringAt: (p: Vec3) => ringAt(p)?.name ?? null,
    }
}

export type WildsT = ReturnType<typeof Wilds>
