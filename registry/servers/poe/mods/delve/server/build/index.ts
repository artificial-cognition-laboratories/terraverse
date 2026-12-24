// A hero's build (sprint 196): every grant they have (their passives now; their gear and potions as those come),
// summed, and made into what the engine applies (player.stats: life, speed, harm dealt and taken by element) and
// what Delve's own systems read (mana, regeneration, XP and coin found). Set again whenever a source changes.
import { RULES } from "../rules"
import type { HeroesT } from "../hero"
import { TREE } from "../tree/nodes"
import { read, sum, type Grant } from "./grants"

const B = RULES.build
/** What each passive grants, read from its lines once. */
const PASSIVES = new Map(TREE.nodes.map(n => [n.id, n.says.map(read).filter(g => g !== null)]))
/** Where a hero's grants come from: each asked as the build's summed. */
export type Source = (player: Player) => readonly Partial<Grant>[]

export function Build(opts: { heroes: HeroesT }) {
    const sources: Source[] = []
    const held = new Map<string, Grant>()
    const changed = new Set<(player: Player) => void>()

    const pct = (n: number) => 1 + n / 100
    const turned = (n: number) => 1 - Math.min(B.cap, Math.max(-B.cap, n / 100))

    function refresh(player: Player): void {
        const g = sum(sources.flatMap(s => s(player)))
        held.set(player.name, g)
        const level = opts.heroes.level(player)
        player.stats.set({
            life: Math.max(1, Math.round((B.life + B.lifePerLevel * (level - 1) + g.life) * pct(g.lifePct))),
            speed: Math.min(2, Math.max(0.5, pct(g.speedPct))),
            dealt: {
                physical: pct(g.physicalPct),
                cold: pct(g.coldPct + g.spellPct),
                fire: pct(g.firePct + g.spellPct),
                storm: pct(g.stormPct + g.spellPct),
            },
            taken: { physical: turned(g.armourPct), cold: turned(g.coldRes), fire: turned(g.fireRes), storm: turned(g.stormRes) },
        })
        for (const fn of changed) fn(player)
    }

    // their passives: each taken node's lines
    sources.push(player => opts.heroes.tree(player).flatMap(id => PASSIVES.get(id) ?? []))
    opts.heroes.onChange(refresh)

    return {
        /** Another source of grants (gear, potions); refresh a player's build when it changes for them. */
        source(s: Source): void { sources.push(s) },
        refresh: refresh,
        /** Their grants summed, as last refreshed. */
        of: (player: Player): Grant => held.get(player.name) ?? sum([]),
        onChange(fn: (player: Player) => void): void { changed.add(fn) },
        /** A kill's or a chest's pay, more by what they find. */
        async pay(player: Player, e: { xp: number; coins: number }): Promise<void> {
            const g = held.get(player.name) ?? sum([])
            await opts.heroes.earn(player, { xp: Math.round(e.xp * pct(g.xpPct)), coins: Math.round(e.coins * pct(g.coinPct)) })
        },
    }
}

export type BuildT = ReturnType<typeof Build>
export type PayT = Pick<BuildT, "pay">
