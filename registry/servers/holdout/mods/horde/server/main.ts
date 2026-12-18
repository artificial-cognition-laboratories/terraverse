// Horde: Holdout's rules (sprint 186, a first playable; the whole game is the server's README.md). One match at a
// time: the yard built new, the players in it with a pistol, round after round of the undead. Dead, you're out
// till the next round; everyone dead at once is the end, a summary, then a new match.
import { Horde, type HordeT } from "./horde"
import { PAY, Points } from "./points"
import { Yard, type YardT } from "./yard"

const PRICE = { door: 750, shotgun: 1000, shells: 500 } as const
const LOADOUT: readonly [ItemName, number][] = [["arms:pistol", 1], ["arms:pistol_round", 60]]
const NEXT_MATCH = 10 // s the summary shows before a new match

// the game's creatures are its own, and the dead wait for the round
game.worlds.wild(false)
game.players.respawning(false, "Out until the next round.")

const points = Points()
let yard: YardT | null = null
let horde: HordeT | null = null
let offers: { remove(): void }[] = []
let guard: Disposer | null = null
let kills = 0
let ending = false

const living = () => game.players.list().filter(p => p.hp > 0)

// a prompt whose refusal is shown to whoever held it
function offer(area: Area, e: { text: string; cost?: string | number; hold?: number }, fn: (player: Player) => void): void {
    offers.push(yard!.world.prompt(area, e, player => {
        try {
            fn(player)
        } catch (err) {
            if (!(err instanceof Refused)) throw err
            player.ui.toast(err.message)
        }
    }))
}

function ready(player: Player): void {
    const y = yard!
    if (player.hp === 0) player.revive()
    player.place(y.start, y.world)
    for (const [item, n] of LOADOUT) if (player.count(item) < n) player.give(item, n - player.count(item))
    points.show(player)
}

function shown(player: Player): void {
    const h = horde
    if (!h) return
    player.ui.hud("ui:counter", { label: "Round", value: h.round }, { at: "top", as: "round" })
    player.ui.hud("ui:counter", { label: "Left", value: h.left }, { at: "top", as: "left" })
}

async function begin(): Promise<void> {
    const y = yard!
    ending = false
    kills = 0
    await y.build()
    for (const o of offers) o.remove()
    offers = []
    guard?.()
    guard = y.world.guard(y.whole, { break: "nobody", place: "nobody", reason: "The yard holds as it's built." })
    for (const p of game.players.list()) p.ui.hud("ui:summary", null)

    // put a board back, at each window
    for (const win of y.windows)
        offer({ min: win.boards[0]!, max: win.boards[win.boards.length - 1]! }, { text: "Hold F: board up", hold: 0.6 }, player => {
            if (!y.board(win)) throw new Refused("It's boarded up.")
            points.boarded(player)
        })
    // the door to the Store
    const door = { text: "Hold F: open the door", cost: PRICE.door, hold: 0.5 }
    offer(y.door, door, player => {
        points.spend(player, PRICE.door)
        y.openDoor()
        horde?.open("store")
        for (const p of game.players.list()) p.ui.toast(`${player.name} opened the Store.`)
    })
    // the shotgun on its wall, and shells once you have it
    offer(y.gun, { text: "Hold F: shotgun, or its shells", cost: `${PRICE.shotgun} / ${PRICE.shells}`, hold: 0.5 }, player => {
        const has = player.count("arms:shotgun") > 0
        points.spend(player, has ? PRICE.shells : PRICE.shotgun)
        if (!has) player.give("arms:shotgun", 1)
        player.give("arms:shell", 24)
    })

    points.reset(game.players.list())
    horde = Horde({ yard: y, living: living, said: text => { for (const p of game.players.list()) p.ui.toast(text) } })
    horde.on(() => { for (const p of game.players.list()) shown(p) })
    // each new round: the dead stand again at the start, and boards pay again
    let was = 0
    horde.on(round => {
        if (round === was) return
        was = round
        points.round()
        for (const p of game.players.list()) if (p.hp === 0) ready(p)
    })
    for (const p of game.players.list()) ready(p)
    horde.start()
    console.log(`a match begins: the yard built at ${y.start.join(", ")}`)
}

function end(): void {
    if (ending || !horde) return
    ending = true
    const reached = horde.round
    console.log(`overrun in round ${reached}, ${kills} killed`)
    horde.stop()
    for (const p of game.players.list())
        p.ui.hud("ui:summary", {
            title: "Overrun",
            rows: [["Rounds survived", String(Math.max(0, reached - 1))], ["Kills", String(kills)], ["Your points", String(points.of(p))]],
        }, { at: "crosshair" })
    game.time.after({ seconds: NEXT_MATCH }, () => void begin())
}

game.players.on("join", async player => {
    player.tell(`Hold out, ${player.name}.`)
    if (!yard) {
        // the first to come decides where the yard stands, kept from then on
        const kept = await mod.store.get("yard")
        const world = kept ? game.worlds.get(kept.world) : player.world
        const [sx, , sz] = world.spawn
        const at: Vec3 = kept?.at ?? [Math.round(sx) - 12, world.ground(Math.round(sx), Math.round(sz)), Math.round(sz) - 8]
        if (!kept) await mod.store.set("yard", { world: world.name, at: at })
        yard = Yard({ world: world, at: at })
        scored(world)
        await begin()
        return
    }
    ready(player)
    shown(player)
})

// what the horde pays: a hit, a kill, more for one whose last wound was to the head
function scored(world: World): void {
    const head = new Set<number>()
    world.bodies.on("hurt", e => {
        if (!horde?.ours(e.body)) return
        if (e.part === "head") head.add(e.body.id)
        else head.delete(e.body.id)
        if (e.player && e.hp > 0) points.add(e.player, PAY.hit)
    })
    world.bodies.on("died", e => {
        if (!horde?.died(e.body)) return
        kills++
        console.log(`a kill${e.player ? ` by ${e.player.name}` : ""}: ${horde.left} left`)
        if (e.player) points.add(e.player, head.has(e.body.id) ? PAY.headshot : PAY.kill)
        head.delete(e.body.id)
    })
}

// an admin's: the horde culled (a drop, later; for testing now), or the match ended as if overrun
game.commands.create(["horde", "cull"], {
    description: "Kill every zombie on the map, paid to you",
    permission: "horde:admin",
    run({ player, reply }) {
        if (!yard || !horde) throw new Refused("No match is running.")
        const ours = yard.world.bodies.near(yard.start, 96).filter(b => horde!.ours(b))
        for (const b of ours) b.hurt(10000, player ? { by: player } : {})
        reply(`Culled ${ours.length}.`)
    },
})
game.commands.create(["horde", "end"], {
    description: "End the match as if everyone fell",
    permission: "horde:admin",
    run({ reply }) {
        if (!horde) throw new Refused("No match is running.")
        end()
        reply("Overrun.")
    },
})

game.players.on("died", () => {
    if (horde && living().length === 0) end()
})
