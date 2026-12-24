// Potions (sprint 196): drunk from the hand (the engine's `drink`), each a grant to the build for its seconds, or
// life or mana back over them. Drinking one already running starts it again.
import type { BuildT } from "../build"
import type { Grant } from "../build/grants"
import { RULES } from "../rules"

const P = RULES.potions
type Kind = keyof typeof P.kinds

const glass = art.material({ matter: "glass", base: ["#2a3038", "#4a5868", "#7a90a8", "#b8c8d8"], rough: 0.1, metal: 0.2 })
const cork = art.material({ matter: "wood", base: ["#5a3a20", "#7a5230", "#946a40"] })
const liquid = (base: string[]) => art.material({ matter: "water", base: base, rough: 0.15 })

/** Each potion, by item. */
export const POTIONS = new Map<string, Kind>()
for (const [kind, def] of Object.entries(P.kinds) as [Kind, (typeof P.kinds)[Kind]][]) {
    const bottle = shape.union(
        shape.capsule({ from: [8, 3], to: [8, 7], r: 4, material: liquid([...def.colour]) }),
        shape.box({ at: [8, 10.5], size: [2.6, 3, 2.6], bevel: 0.6, material: glass }),
        shape.box({ at: [8, 12.8], size: [3, 1.8, 3], bevel: 0.5, material: cork }),
    )
    const item = content.items.create(`delve:${kind}_potion`, { description: `${def.name} (${def.says})`, shape: bottle, drink: true })
    POTIONS.set(item.name, kind)
}

export function Potions(opts: { build: BuildT; heal: (player: Player, life: number, mana: number) => void }) {
    // by player: each running potion, when it ends
    const running = new Map<string, Map<Kind, number>>()
    const now = () => Date.now() / 1000

    opts.build.source(player => {
        const mine = running.get(player.name)
        if (!mine) return []
        const out: Partial<Grant>[] = []
        for (const [kind, until] of mine) if (until > now()) out.push(P.kinds[kind].grant)
        return out
    })

    game.players.on("drink", e => {
        const kind = POTIONS.get(e.item)
        if (!kind) return
        const def = P.kinds[kind]
        const mine = running.get(e.player.name) ?? new Map<Kind, number>()
        running.set(e.player.name, mine)
        mine.set(kind, now() + def.seconds)
        e.player.ui.toast(`${def.name}: ${def.says}`, { seconds: 2 })
        opts.build.refresh(e.player)
    })

    // each tick: life and mana back from what's running; the build refreshed as one runs out
    const TICK = 0.25
    game.time.every({ seconds: TICK }, () => {
        for (const p of game.players.list()) {
            const mine = running.get(p.name)
            if (!mine) continue
            let ended = false
            for (const [kind, until] of mine) {
                const def = P.kinds[kind]
                if (until <= now()) { mine.delete(kind); ended = true; continue }
                if (def.life || def.mana) opts.heal(p, (def.life / def.seconds) * TICK, (def.mana / def.seconds) * TICK)
            }
            if (ended) opts.build.refresh(p)
        }
    })
    game.players.on("leave", p => { running.delete(p.name) })

    return {
        /** What's running for them, each with its seconds left. */
        running(player: Player): { kind: Kind; name: string; left: number; seconds: number }[] {
            return [...(running.get(player.name) ?? [])].map(([kind, until]) => ({ kind: kind, name: P.kinds[kind].name, left: Math.max(0, until - now()), seconds: P.kinds[kind].seconds }))
        },
    }
}

export type PotionsT = ReturnType<typeof Potions>
