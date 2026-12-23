// The vitals (sprint 195): what each hero's HUD shows of them, life and mana in their orbs, the flasks beside life
// and the spells they carry beside mana, sent as it changes. Life is the game's own. Mana is ours: each spell cast
// (players.on("cast")) spends its cost, it comes back by the second, and a spell they can't pay for is locked, the
// engine refusing it with the reason. The flasks aren't drunk yet: the HUD ahead of the game.
import { RULES } from "../rules"
import type { HeroesT } from "../hero"

const SPELLS = RULES.spells
const TICK = 0.25 // s

export function Vitals(opts: { heroes: HeroesT }) {
    const sent = new Map<string, string>()
    const mana = new Map<string, number>()
    const locked = new Map<string, Set<string>>() // by player: the spells locked for them now

    function most(player: Player): number {
        return RULES.mana.base + RULES.mana.perLevel * (opts.heroes.level(player) - 1)
    }

    /** Each spell locked if they can't pay for it, let go once they can: told only as it changes. */
    function gate(player: Player, now: number): void {
        const was = locked.get(player.name) ?? new Set<string>()
        for (const s of SPELLS) {
            const short = now < s.cost
            if (short === was.has(s.id)) continue
            if (short) {
                player.spells.lock(s.id, `Not enough mana: ${s.name} costs ${s.cost}`)
                was.add(s.id)
            } else {
                player.spells.unlock(s.id)
                was.delete(s.id)
            }
        }
        locked.set(player.name, was)
    }

    function show(player: Player): void {
        const top = most(player)
        const now = Math.min(top, (mana.get(player.name) ?? top) + RULES.mana.regen * TICK)
        mana.set(player.name, now)
        gate(player, now)
        const life = { hp: player.hp, hpMax: player.hpMax, flasks: RULES.flasks.map(f => ({ ...f, charges: f.most })) }
        const magic = {
            mana: Math.floor(now),
            manaMax: top,
            spells: SPELLS.map(s => ({ ...s, key: "", held: player.count(s.id) > 0, dry: now < s.cost })),
        }
        const said = JSON.stringify([life, magic])
        if (sent.get(player.name) === said) return
        sent.set(player.name, said)
        player.ui.hud("delve:life", life, { at: "bottom-left" })
        player.ui.hud("delve:mana", magic, { at: "bottom-right" })
    }

    game.time.every({ seconds: TICK }, () => { for (const p of game.players.list()) show(p) })
    game.players.on("cast", e => {
        const spell = SPELLS.find(s => s.id === e.item)
        if (!spell) return
        const now = Math.max(0, (mana.get(e.player.name) ?? most(e.player)) - spell.cost)
        mana.set(e.player.name, now)
        gate(e.player, now)
    })
    game.players.on("leave", p => {
        sent.delete(p.name)
        mana.delete(p.name)
        locked.delete(p.name)
    })

    return {
        /** A hero come: their own vitals drawn, the game's hearts put away, every spell theirs to cast till mana says. */
        joined(player: Player): void {
            player.ui.stock({ health: false, breath: false })
            sent.delete(player.name)
            for (const s of SPELLS) player.spells.unlock(s.id)
            locked.set(player.name, new Set())
            show(player)
        },
    }
}

export type VitalsT = ReturnType<typeof Vitals>
