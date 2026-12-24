// The town's three shops (sprint 196): the forge (weapons, spell items, and imbuing a sword), the armourer (armour,
// piece by piece) and the apothecary (potions). Each a Shop with its own wares, from rules.ts.
import { PIECES } from "../gear/armour"
import { BLADES } from "../gear/blades"
import { POTIONS } from "../gear/potions"
import type { HeroesT } from "../hero"
import { RULES } from "../rules"
import { Shop, type Ware } from "./shop"

export function Shops(opts: { heroes: HeroesT }) {
    const has = (player: Player, item: string) => player.count(item) > 0 || Object.values(player.worn()).includes(item as ItemName)

    const forge = Shop({
        heroes: opts.heroes,
        title: "The forge",
        wares: player => [
            ...RULES.wares.map((w): Ware => ({ id: w.id, name: w.name, says: w.says, cost: w.cost, section: w.section, why: has(player, w.id) ? "Yours" : null })),
            // imbuing: their plain sword taken, the imbued one given
            ...[...BLADES].map(([id, b]): Ware => {
                const i = RULES.imbue[b.element]
                return {
                    id: id, name: `${i.name} ${b.from.endsWith("longsword") ? "longsword" : "shortsword"}`, says: `+${b.harm} ${b.element} each blow`,
                    cost: i.cost, section: "Imbue a sword",
                    why: has(player, id) ? "Yours" : player.count(b.from) === 0 ? `Bring a plain ${b.from.endsWith("longsword") ? "longsword" : "shortsword"}` : null,
                }
            }),
        ],
        sell(player, id) {
            const blade = BLADES.get(id)
            if (blade) player.take(blade.from, 1)
            player.give(id as ItemName, 1)
        },
    })

    const armourer = Shop({
        heroes: opts.heroes,
        title: "The armourer",
        wares: player => [...PIECES.values()].map((p): Ware => ({
            id: p.item, name: `${p.set[0]!.toUpperCase()}${p.set.slice(1)} ${{ head: "helm", chest: "hauberk", legs: "greaves", feet: "boots" }[p.slot]}`,
            says: `+${p.armour}% armour`, cost: Math.round(RULES.armour.cost[p.set] * RULES.armour.slots[p.slot] * 4),
            section: `${p.set[0]!.toUpperCase()}${p.set.slice(1)}`, why: has(player, p.item) ? "Yours" : null,
        })),
        sell: (player, id) => { player.give(id as ItemName, 1) },
    })

    const apothecary = Shop({
        heroes: opts.heroes,
        title: "The apothecary",
        wares: () => [...POTIONS].map(([id, kind]): Ware => {
            const k = RULES.potions.kinds[kind]
            return { id: id, name: k.name, says: k.says, cost: RULES.potions.cost[kind], section: kind === "life" || kind === "mana" ? "Restoring" : "Brews", why: null }
        }),
        sell: (player, id) => { player.give(id as ItemName, 1) },
    })

    return { forge: forge, armourer: armourer, apothecary: apothecary }
}

export type ShopsT = ReturnType<typeof Shops>
