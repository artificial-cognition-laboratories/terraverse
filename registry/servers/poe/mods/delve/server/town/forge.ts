// The forge (sprint 195): its wares for coin, opened by holding F at the anvil. Each sale is decided here; the
// panel shows what it's sent next, the hero's coins as they change.
import { RULES } from "../rules"
import type { HeroesT } from "../hero"

export function Forge(opts: { heroes: HeroesT }) {
    const open = new Map<string, Panel<{ buy: [id: string] }>>()

    const wares = (player: Player) => RULES.wares.map(w => ({
        id: w.id,
        name: w.name,
        cost: w.cost,
        why: player.count(w.id) > 0 ? "Yours" : null,
    }))
    const props = (player: Player) => ({ coins: opts.heroes.coins(player), wares: wares(player) })

    async function buy(player: Player, id: string): Promise<void> {
        const ware = RULES.wares.find(w => w.id === id)
        if (!ware) throw new Refused("The forge has none of those.")
        if (player.count(ware.id) > 0) throw new Refused("You have one.")
        await opts.heroes.spend(player, ware.cost)
        player.give(ware.id, 1)
        player.ui.toast(`Bought: ${ware.name}`)
        open.get(player.name)?.update(props(player))
    }

    opts.heroes.onChange(player => open.get(player.name)?.update(props(player)))

    return {
        open(player: Player): void {
            if (open.has(player.name)) return
            const panel = player.ui.open("delve:forge", props(player), { title: "The forge" })
            panel.on("buy", id => buy(player, id))
            panel.on("close", () => { open.delete(player.name) })
            open.set(player.name, panel)
        },
    }
}

export type ForgeT = ReturnType<typeof Forge>
