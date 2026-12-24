// Camps (sprint 196): what's raided in the wilds. Each sleeps till a hero comes near; then its guards and chief
// stand round its fire, waiting, and come for anyone who walks in or hurts one of them. With all of them dead the
// chest opens (held): coin and XP to everyone who fought, its loot, and the camp is the town's: its banner turned,
// nothing stands there again. Left with its chest shut, a cleared camp regroups after a while.
import { piecesOf, type SetName } from "../gear/armour"
import { POTIONS } from "../gear/potions"
import { RULES } from "../rules"
import type { PayT } from "../build"
import { declare, GUARD_SPOTS, LAYOUTS, SIZE } from "./layouts"
import { Look } from "./look"
import { site, type Kept } from "./site"

const C = RULES.camps
const look = Look()
declare(look)

type State = "asleep" | "waiting" | "fighting" | "cleared" | "claimed"
type Camp = { kept: Kept; scene: PlacedScene; state: State; bodies: Map<number, Body>; fought: Set<string>; smoke: { stop(): void } | null }

export function Camps(opts: { world: World; middle: Vec3; lair: Vec3; pay: PayT }) {
    const camps: Camp[] = []
    const flat = (p: Vec3, q: Vec3) => Math.hypot(p[0] - q[0], p[2] - q[2])
    const living = () => game.players.list().filter(p => p.hp > 0 && p.world.name === opts.world.name)
    const ringOf = (c: Camp) => C.rings[c.kept.ring]!

    async function save(): Promise<void> {
        await mod.store.set("camps", camps.map(c => c.kept))
    }

    function placed(kept: Kept): PlacedScene {
        const l = LAYOUTS[kept.layout % LAYOUTS.length]!
        return opts.world.scenes.place(l.name, [kept.at[0] - SIZE / 2, kept.at[1], kept.at[2] - SIZE / 2])
    }

    /** Its guards and chief stood round the fire, waiting. False if its land isn't made yet. */
    function stand(c: Camp): boolean {
        const r = ringOf(c)
        let spot = 0
        try {
            const chief = opts.world.bodies.spawn(r.chief.species as BlockName, c.scene.point("chief"), { genes: r.chief.genes, hp: r.chief.hp })
            chief.hold()
            c.bodies.set(chief.id, chief)
            for (const g of r.guards)
                for (let i = 0; i < g.n; i++) {
                    const b = opts.world.bodies.spawn(g.species as BlockName, c.scene.point(`g${spot++ % GUARD_SPOTS}`))
                    b.hold()
                    c.bodies.set(b.id, b)
                }
        } catch (e) {
            console.log(`delve: ${c.kept.name} can't stand yet: ${(e as Error).message}`)
            for (const b of c.bodies.values()) b.remove()
            c.bodies.clear()
            return false
        }
        c.fought.clear()
        c.state = "waiting"
        console.log(`delve: ${c.kept.name} woke, ${c.bodies.size} standing`)
        return true
    }

    function banner(c: Camp, block: string): void {
        const at = c.scene.point("banner")
        opts.world.set(at, block as BlockName)
        opts.world.set([at[0], at[1] + 1, at[2]], block as BlockName)
    }

    function looked(): void {
        const players = living()
        for (const c of camps) {
            if (c.state === "claimed" || c.state === "cleared") continue
            const near = players.filter(p => flat(p.position, c.kept.at) < C.wake)
            if (c.state === "asleep") {
                if (near.length > 0 && stand(c))
                    for (const p of near) p.ui.toast(`${c.kept.name}: ${ringOf(c).chief.title} and ${c.bodies.size - 1} more`, { seconds: 4 })
                continue
            }
            // nobody near: the camp sleeps again, its people gone till someone comes (its dead come back)
            if (near.length === 0) {
                for (const b of c.bodies.values()) b.remove()
                c.bodies.clear()
                c.state = "asleep"
                continue
            }
            const close = near.filter(p => flat(p.position, c.kept.at) < C.alarm)
            if (c.state === "waiting" && close.length > 0) c.state = "fighting"
            if (c.state !== "fighting") continue
            for (const b of c.bodies.values()) {
                if (!b.alive) continue
                let best: Player | null = null, d = Infinity
                for (const p of near) if (flat(p.position, b.position) < d) { d = flat(p.position, b.position); best = p }
                if (best && flat(best.position, c.kept.at) < C.leash) b.chase(best)
                else b.go(c.scene.point("fire"))
            }
        }
    }

    function cleared(c: Camp): void {
        c.state = "cleared"
        console.log(`delve: ${c.kept.name} cleared`)
        for (const p of living()) if (flat(p.position, c.kept.at) < C.wake)
            p.ui.toast(`${c.kept.name} is cleared: open its chest`, { seconds: 5 })
        game.time.after({ seconds: C.regroup }, () => { if (c.state === "cleared") c.state = "asleep" })
    }

    async function open(c: Camp, player: Player): Promise<void> {
        if (c.state === "claimed") throw new Refused("Empty: the town holds this camp.")
        if (c.state !== "cleared") throw new Refused(`Locked: ${c.kept.name}'s people still stand.`)
        c.state = "claimed"
        c.kept.claimed = true
        c.smoke?.stop()
        c.smoke = null
        banner(c, look.town)
        opts.world.effects.play(look.loot, c.scene.point("fire"))
        const r = ringOf(c)
        c.fought.add(player.name)
        for (const name of c.fought) {
            const p = game.players.get(name as AccountName)
            if (!p) continue
            const [lo, hi] = r.coins
            const coins = lo + Math.floor(Math.random() * (hi - lo + 1))
            await opts.pay.pay(p, { xp: r.xp, coins: coins })
            const found = loot(p, r.loot)
            p.ui.toast(`${c.kept.name} taken: ${coins} coin, ${r.xp} XP${found.length ? `, ${found.join(", ")}` : ""}`, { seconds: 6 })
        }
        await save()
        console.log(`delve: ${c.kept.name} taken by ${player.name}`)
        const held = camps.filter(k => k.kept.ring === c.kept.ring && k.kept.claimed).length
        game.announce(`${player.name} took ${c.kept.name} (${held} of ${camps.filter(k => k.kept.ring === c.kept.ring).length} in ${c.kept.ring}).`)
    }

    /** A chest's armour: a piece of each set it holds, one they haven't got if there is one. → what was given. */
    function loot(player: Player, l: Record<string, number>): string[] {
        const given: string[] = []
        for (const [set, n] of Object.entries(l)) {
            if (set === "potions") {
                const all = [...POTIONS.keys()] as ItemName[]
                for (let i = 0; i < n; i++) player.give(all[Math.floor(Math.random() * all.length)]!, 1)
                given.push(`${n} potions`)
                continue
            }
            const pieces = piecesOf(set as SetName)
            for (let i = 0; i < n; i++) {
                const lacking = pieces.filter(p => player.count(p.item) === 0 && !Object.values(player.worn()).includes(p.item))
                const pool = lacking.length ? lacking : pieces
                const piece = pool[Math.floor(Math.random() * pool.length)]!
                player.give(piece.item, 1)
                given.push(`${set} ${piece.slot === "chest" ? "hauberk" : piece.slot}`)
            }
        }
        return given
    }

    opts.world.bodies.on("hurt", e => {
        const c = camps.find(k => k.bodies.has(e.body.id))
        if (!c) return
        if (e.player) c.fought.add(e.player.name)
        if (c.state === "waiting") c.state = "fighting"
    })
    opts.world.bodies.on("died", e => {
        const c = camps.find(k => k.bodies.has(e.body.id))
        if (!c) return
        if (e.player) c.fought.add(e.player.name)
        c.bodies.delete(e.body.id)
        if (c.bodies.size === 0 && c.state === "fighting") cleared(c)
    })

    game.time.every({ seconds: 1 }, looked)

    return {
        /** Sited (the first time) or read back, and each laid down the first time: its land made first. */
        async build(kept: Kept[] | undefined): Promise<void> {
            const fresh = !kept
            for (const k of kept ?? site({ world: opts.world, middle: opts.middle, lair: opts.lair })) {
                const c: Camp = { kept: k, scene: placed(k), state: k.claimed ? "claimed" : "asleep", bodies: new Map(), fought: new Set(), smoke: null }
                camps.push(c)
                if (fresh) await c.scene.build()
                if (!k.claimed) c.smoke = opts.world.effects.play(look.smoke, c.scene.point("fire"))
                opts.world.prompt(c.scene.area("chest"), { text: `${k.name}'s chest`, hold: 1 }, p => open(c, p))
            }
            if (fresh) await save()
            console.log(`delve: ${camps.length} camps (${camps.filter(c => c.kept.claimed).length} the town's)`)
        },
        /** The nearest camp the town doesn't hold, to a place: for an admin. */
        nearest(p: Vec3): { name: string; at: Vec3; bodies: Body[]; open: (player: Player) => Promise<void> } | null {
            let best: Camp | null = null
            for (const c of camps) if (c.state !== "claimed" && (!best || flat(c.kept.at, p) < flat(best.kept.at, p))) best = c
            return best && { name: best.kept.name, at: best.kept.at, bodies: [...best.bodies.values()], open: (player: Player) => open(best!, player) }
        },
        /** How many camps the town holds in a ring, and how many there are. */
        held(ring: string): { held: number; of: number } {
            const of = camps.filter(c => c.kept.ring === ring)
            return { held: of.filter(c => c.kept.claimed).length, of: of.length }
        },
        list: () => camps.map(c => ({ name: c.kept.name, ring: c.kept.ring, at: c.kept.at, claimed: c.kept.claimed })),
    }
}

export type CampsT = ReturnType<typeof Camps>
