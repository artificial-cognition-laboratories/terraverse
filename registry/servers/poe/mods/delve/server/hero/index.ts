// A hero (sprint 195): each player's level, XP and coin, kept by account between visits and shown on their HUD
// as they change. Earned by killing; coin spent at the forge, some lost by dying.
import { RULES } from "../rules"

const { base: BASE, growth: GROWTH, top: TOP } = RULES.levels

type Kept = { xp: number; coins: number; tree: readonly string[] }
const NEW: Kept = { xp: 0, coins: 0, tree: ["start"] }

/** XP from level n to n + 1. */
export function toNext(level: number): number {
    return Math.round(BASE * Math.pow(level, GROWTH))
}

/** The level a total of XP makes, and how far into it. */
export function levelOf(xp: number): { level: number; into: number; need: number } {
    let level = 1, left = xp
    while (level < TOP && left >= toNext(level)) {
        left -= toNext(level)
        level++
    }
    return { level: level, into: left, need: level < TOP ? toNext(level) : 0 }
}

export function Heroes() {
    const held = new Map<string, Kept>()
    const changed = new Set<(player: Player) => void>()

    function of(player: Player): Kept {
        return held.get(player.name) ?? NEW
    }
    function shown(player: Player): void {
        const k = of(player)
        const l = levelOf(k.xp)
        player.ui.hud("delve:coins", { coins: k.coins }, { at: "top-left" })
        player.ui.hud("delve:xp", { level: l.level, into: l.into, need: l.need }, { at: "bottom" })
    }
    async function kept(player: Player, k: Kept): Promise<void> {
        held.set(player.name, k)
        shown(player)
        for (const fn of changed) fn(player)
        await mod.store.update("heroes", all => ({ ...(all ?? {}), [player.name]: k }))
    }

    return {
        /** Come back: what they had, from the store, on their HUD. */
        async joined(player: Player): Promise<void> {
            const all = await mod.store.get("heroes")
            held.set(player.name, { ...NEW, ...all?.[player.name] })
            shown(player)
        },
        level: (player: Player) => levelOf(of(player).xp).level,
        /** The passives they've taken, the start first. */
        tree: (player: Player) => of(player).tree,
        /** A point a level past the first, less those spent. */
        points: (player: Player) => levelOf(of(player).xp).level - 1 - (of(player).tree.length - 1),
        async setTree(player: Player, tree: readonly string[]): Promise<void> {
            await kept(player, { ...of(player), tree: tree })
        },
        coins: (player: Player) => of(player).coins,
        /** A kill's pay; a level gained is told, and heals them. */
        async earn(player: Player, e: { xp: number; coins: number }): Promise<void> {
            const before = levelOf(of(player).xp).level
            const k = of(player)
            await kept(player, { ...k, xp: k.xp + e.xp, coins: k.coins + e.coins })
            const after = levelOf(of(player).xp).level
            if (after > before) {
                player.heal(player.hpMax)
                player.ui.toast(`Level ${after}`, { seconds: 4 })
            }
        },
        /** Paid for, or refused saying how many more coins they need. */
        async spend(player: Player, n: number): Promise<void> {
            const k = of(player)
            if (k.coins < n) throw new Refused(`${n - k.coins} more coins.`)
            await kept(player, { ...k, coins: k.coins - n })
        },
        /** Dead: the toll taken from their purse. → how much. */
        async died(player: Player): Promise<number> {
            const k = of(player)
            const lost = Math.floor(k.coins * RULES.deathToll)
            if (lost > 0) await kept(player, { ...k, coins: k.coins - lost })
            return lost
        },
        /** Their purse or XP moved. */
        onChange(fn: (player: Player) => void): void {
            changed.add(fn)
        },
    }
}

export type HeroesT = ReturnType<typeof Heroes>
