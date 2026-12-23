// Delve (sprint 195, a first playable; the game is the server's game.md): a town at the middle of a disc, wilds
// round it that get meaner the further out, and the Warden in its lair. Kill for XP and coin; spend coin at the
// forge; die and lose a tenth of your purse.
//
// This file is the game's parts and how they're wired, nothing else. The numbers it's balanced by are rules.ts.
import { Boss } from "./boss"
import { Heroes } from "./hero"
import { RULES } from "./rules"
import { Forge } from "./town/forge"
import { Town, type TownT } from "./town"
import { Passives } from "./tree"
import { Vitals } from "./vitals"
import { Wilds } from "./wilds"

// the game's creatures are its own: none found wild but what the wilds send
game.worlds.wild(false)

const heroes = Heroes()
const forge = Forge({ heroes: heroes })
const passives = Passives({ heroes: heroes })
const vitals = Vitals({ heroes: heroes })

// G opens the passive tree, in place of the wiki
game.keys.take("wiki", { label: "Passives" }, player => passives.open(player))
let town: TownT | null = null

/** The town, the wilds and the lair, the first time anyone comes: built then, and kept where they stand. */
async function found(player: Player): Promise<TownT> {
    const kept = await mod.store.get("town")
    const world = kept ? game.worlds.get(kept.world) : player.world
    const [sx, , sz] = world.spawn
    const at: Vec3 = kept?.at ?? [Math.round(sx), world.ground(Math.round(sx), Math.round(sz)), Math.round(sz)]
    const t = Town({ world: world, at: at })
    const boss = Boss({ world: world, middle: t.middle, heroes: heroes })
    if (!kept) {
        await t.build()
        await boss.build()
        await mod.store.set("town", { world: world.name, at: at })
    }
    world.guard(t.whole, { break: "nobody", place: "nobody", reason: "The town stands as it's built." })
    world.prompt(t.anvil, { text: "Hold F: the forge", hold: 0.3 }, p => forge.open(p))
    world.prompt(t.armourer, { text: "The armourer's", hold: 0.3 }, () => {
        throw new Refused("Shut: there's no armour in the game yet.")
    })
    Wilds({ world: world, middle: t.middle, heroes: heroes })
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
    vitals.joined(player)
    for (const [item, n] of RULES.loadout) if (player.count(item) < n) player.give(item, n - player.count(item))
    for (const egg of RULES.dev.eggs) if (player.count(egg) < 1) player.give(egg, 1)
    player.place(town.middle, town.world)
    player.ui.toast(`Welcome, ${player.name}. The forge is on the square's north side; the Warden waits out east.`, { seconds: 6 })
})

game.players.on("died", async e => {
    const lost = await heroes.died(e.player)
    if (lost > 0) e.player.ui.toast(`You dropped ${lost} coins.`)
})
