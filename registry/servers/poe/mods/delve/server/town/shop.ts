// A shop (sprint 196): wares for coin in a panel, opened by holding F at its counter. What's on offer and what a sale
// does are the shop's own (the forge's, the armourer's, the apothecary's); deciding each sale, taking the coin and
// keeping the panel up to date are here.
import type { HeroesT } from "../hero"

/** Something offered: `why` is why it can't be bought now (shown, and the sale refused), null if it can. */
export type Ware = { id: string; name: string; says: string; cost: number; section: string; why: string | null }

export function Shop(opts: {
    heroes: HeroesT
    title: string
    wares: (player: Player) => Ware[]
    /** The sale made, once paid for: what they get. */
    sell: (player: Player, id: string) => void
}) {
    const open = new Map<string, Panel<{ buy: [id: string] }>>()
    const props = (player: Player) => ({ title: opts.title, coins: opts.heroes.coins(player), wares: opts.wares(player) })

    async function buy(player: Player, id: string): Promise<void> {
        const ware = opts.wares(player).find(w => w.id === id)
        if (!ware) throw new Refused(`The ${opts.title.toLowerCase()} has none of those.`)
        if (ware.why) throw new Refused(ware.why)
        await opts.heroes.spend(player, ware.cost)
        opts.sell(player, id)
        console.log(`delve: ${player.name} bought ${id} at the ${opts.title.toLowerCase().replace(/^the /, "")}`)
        player.ui.toast(`Bought: ${ware.name}`)
        open.get(player.name)?.update(props(player))
    }

    opts.heroes.onChange(player => open.get(player.name)?.update(props(player)))

    return {
        open(player: Player): void {
            if (open.has(player.name)) return
            const panel = player.ui.open("delve:shop", props(player), { title: opts.title, frame: "bare" })
            panel.on("buy", id => buy(player, id))
            panel.on("close", () => { open.delete(player.name) })
            open.set(player.name, panel)
        },
    }
}

export type ShopT = ReturnType<typeof Shop>
