// Delve (sprint 195, a first playable; the game is the server's game.md): a town at the middle of a disc, wilds
// round it that get meaner the further out, and the Warden in its lair. Kill for XP and coin; spend coin at the
// forge; die and lose a tenth of your purse.
//
// This file is the game's parts and how they're wired, nothing else. The numbers it's balanced by are rules.ts.
import { Admin } from "./admin"
import { Boss } from "./boss"
import { Build } from "./build"
import { Gear } from "./gear"
import { Potions } from "./gear/potions"
import { Camps, type CampsT } from "./camps"
import { Heroes } from "./hero"
import { RULES } from "./rules"
import { Shops } from "./town/shops"
import { Town, type TownT } from "./town"
import { Passives } from "./tree"
import { Vitals } from "./vitals"
import { Wilds } from "./wilds"

// the game's creatures are its own: none found wild but what the wilds send
game.worlds.wild(false)

const heroes = Heroes()
const build = Build({ heroes: heroes })
const gear = Gear({ build: build })
const shops = Shops({ heroes: heroes })
const passives = Passives({ heroes: heroes })
const vitals = Vitals({ heroes: heroes, build: build })
Potions({ build: build, heal: vitals.restore })

// G opens the passive tree, in place of the wiki
game.keys.take("wiki", { label: "Passives" }, player => passives.open(player))
let town: TownT | null = null
let camps: CampsT | null = null
Admin({ camps: () => camps, build: build, shops: shops })

/** The town, the wilds and the lair, the first time anyone comes: built then, and kept where they stand. */
async function found(player: Player): Promise<TownT> {
    const kept = await mod.store.get("town")
    const world = kept ? game.worlds.get(kept.world) : player.world
    const [sx, , sz] = world.spawn
    const at: Vec3 = kept?.at ?? [Math.round(sx), world.ground(Math.round(sx), Math.round(sz)), Math.round(sz)]
    const t = Town({ world: world, at: at })
    const boss = Boss({ world: world, middle: t.middle, pay: build })
    const c = Camps({ world: world, middle: t.middle, lair: boss.lair, pay: build })
    if (!kept) {
        await t.build()
        await boss.build()
        await mod.store.set("town", { world: world.name, at: at })
    }
    // (a world whose town predates camps has none kept: they're sited and built now)
    await c.build(await mod.store.get("camps"))
    camps = c
    world.guard(t.whole, { break: "nobody", place: "nobody", reason: "The town stands as it's built." })
    world.prompt(t.anvil, { text: "The forge", hold: 0.3 }, p => shops.forge.open(p))
    world.prompt(t.armourer, { text: "The armourer", hold: 0.3 }, p => shops.armourer.open(p))
    world.prompt(t.apothecary, { text: "The apothecary", hold: 0.3 }, p => shops.apothecary.open(p))
    Wilds({ world: world, middle: t.middle, pay: build })
    return t
}
let founding: Promise<TownT> | null = null

game.players.on("join", async player => {
    try {
        town ??= await (founding ??= found(player))
    } catch (e) {
        // said to them as well as the log: without the town there's no game to play
        founding = null
        player.ui.toast(`The town couldn't be built: ${(e as Error).message}`, { seconds: 15 })
        throw e
    }
    await heroes.joined(player)
    gear.joined(player)
    vitals.joined(player)
    for (const [item, n] of RULES.loadout) if (player.count(item) < n) player.give(item, n - player.count(item))
    for (const egg of RULES.dev.eggs) if (player.count(egg) < 1) player.give(egg, 1)
    player.place(town.middle, town.world)
    player.ui.toast(`Welcome, ${player.name}. The forge, the armourer and the apothecary are round the square. Smoke over the trees is a camp to take.`, { seconds: 6 })
})

game.players.on("died", async e => {
    const lost = await heroes.died(e.player)
    if (lost > 0) e.player.ui.toast(`You dropped ${lost} coins.`)
})
