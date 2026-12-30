// The wall (sprints 187, 208): the guns on it, each sold once and its rounds after, and the Crate, which gives one of its own
// and doesn't say which. Open for whoever held F at it. Each sale is decided here; the panel shows what it's sent next.
import { RULES } from "../rules"
import type { PointsT } from "./points"

const CRATE = "crate"
type Sold = { readonly gun: ItemName; readonly name: string; readonly round: ItemName; readonly rounds: number }

export function Wall(opts: { points: PointsT }) {
    const open = new Map<string, { player: Player; panel: Panel<{ buy: [id: string] }> }>()

    // a gun they have is its rounds from then on, at half what it cost
    const wares = (player: Player) => [
        ...RULES.wall.map(w => player.count(w.gun) > 0
            ? { id: w.gun, name: `${w.name} rounds ×${w.rounds}`, cost: w.cost / 2, why: null }
            : { id: w.gun, name: w.name, cost: w.cost, why: null }),
        { id: CRATE, name: "The Crate", cost: RULES.crate.cost, why: null },
    ]
    const props = (player: Player) => ({ points: opts.points.of(player), wares: wares(player) })

    function buy(player: Player, id: string): void {
        console.log(`${player.name} asks the wall for ${id}`)
        const ware = wares(player).find(w => w.id === id)
        if (!ware) throw new Refused("The wall has none of those.")
        opts.points.spend(player, ware.cost)
        const sold = RULES.wall.find(w => w.gun === id) ?? drawn()
        hand(player, sold)
        if (id === CRATE) player.ui.toast(`The Crate gives you the ${sold.name}.`)
        console.log(`${player.name} buys ${ware.name}: ${sold.gun}`)
        refresh(player)
    }

    function refresh(player: Player): void {
        open.get(player.name)?.panel.update(props(player))
    }

    return {
        open(player: Player): void {
            if (open.has(player.name)) return
            const panel = player.ui.open("horde:shop", props(player), { title: "The wall" })
            panel.on("buy", id => buy(player, id))
            panel.on("close", () => { open.delete(player.name) })
            open.set(player.name, { player: player, panel: panel })
            console.log(`the wall opened for ${player.name}`)
        },
        refresh: refresh,
        /** A match over, or a new one: every wall put away. */
        closeAll(): void {
            for (const { panel } of [...open.values()]) panel.close()
        },
    }
}

export type WallT = ReturnType<typeof Wall>

/** A gun and its rounds, or its rounds alone for whoever has it. */
function hand(player: Player, sold: Sold): void {
    if (player.count(sold.gun) === 0) player.give(sold.gun, 1)
    player.give(sold.round, sold.rounds)
}

/** What the Crate gives: each as often as its weight. */
function drawn(): Sold {
    const guns = RULES.crate.guns
    let left = Math.random() * guns.reduce((sum, g) => sum + g.weight, 0)
    return guns.find(g => (left -= g.weight) < 0) ?? guns[0]
}
