// What a hero wears (sprint 196): each worn piece's armour a grant in their build, refreshed as they change it.
import type { BuildT } from "../build"
import { PIECES } from "./armour"

export function Gear(opts: { build: BuildT }) {
    const worn = new Map<string, readonly string[]>()
    opts.build.source(player => (worn.get(player.name) ?? []).flatMap(item => {
        const p = PIECES.get(item)
        return p ? [{ armourPct: p.armour }] : []
    }))
    function wore(player: Player, items: readonly (string | null)[]): void {
        worn.set(player.name, items.filter((i): i is string => i !== null))
        opts.build.refresh(player)
    }
    game.players.on("wear", e => wore(e.player, Object.values(e.worn)))
    game.players.on("leave", p => { worn.delete(p.name) })
    return {
        /** A hero come: what they wear read, into their build. */
        joined(player: Player): void { wore(player, Object.values(player.worn())) },
    }
}

export type GearT = ReturnType<typeof Gear>
