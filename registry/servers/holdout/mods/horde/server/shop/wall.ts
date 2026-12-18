// The wall (sprint 187): the Store's panel, the shotgun and its shells, open for whoever held F at it. Each
// sale is decided here; the panel shows what it's sent next, its points as they change.
import { RULES } from "../rules"
import type { PointsT } from "./points"

const WARES = RULES.wares
type WareId = (typeof WARES)[number]["id"]

export function Wall(opts: { points: PointsT }) {
    const open = new Map<string, { player: Player; panel: Panel<{ buy: [id: string] }> }>()

    // what each costs them, and why not, if it can't be bought at all
    const wares = (player: Player) => WARES.map(w => ({
        id: w.id,
        name: w.name,
        cost: w.cost,
        why: w.id === "shotgun" && player.count("arms:shotgun") > 0 ? "Yours"
            : w.id === "shells" && player.count("arms:shotgun") === 0 ? "Needs the shotgun" : null,
    }))
    const props = (player: Player) => ({ points: opts.points.of(player), wares: wares(player) })

    function buy(player: Player, id: string): void {
        console.log(`${player.name} asks the wall for ${id}`)
        const ware = WARES.find(w => w.id === id)
        if (!ware) throw new Refused("The wall has none of those.")
        const why = wares(player).find(w => w.id === ware.id)?.why
        if (why) throw new Refused(why)
        opts.points.spend(player, ware.cost)
        sold[ware.id](player)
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

const sold: Record<WareId, (player: Player) => void> = {
    shotgun: player => player.give("arms:shotgun", 1),
    shells: player => player.give("arms:shell", 24),
}
