// The match (sprint 186): one at a time, from the yard built new to everyone overrun. It owns the yard and the
// horde, readies players, and tells the game's features when a match begins (to put their prompts in the new
// yard) and when the round changes. Features ask it things; they never reach each other.
import { Horde, type HordeT } from "../horde"
import type { PointsT } from "../shop/points"
import type { WallT } from "../shop/wall"
import { Arena, type ArenaT } from "../arena"
import { RULES } from "../rules"

type Offer = { text: string; cost?: string | number; hold?: number }

export function Match(opts: { points: PointsT; wall: WallT }) {
    let yard: ArenaT | null = null
    let horde: HordeT | null = null
    let offers: { remove(): void }[] = []
    let guard: Disposer | null = null
    let kills = 0
    let ending = false
    const begun = new Set<(yard: ArenaT) => void>()
    const everyone = () => game.players.list()
    const living = () => everyone().filter(p => p.hp > 0)
    const say = (text: string) => { for (const p of everyone()) p.ui.toast(text) }

    function ready(player: Player): void {
        const y = yard!
        if (player.hp === 0) player.revive()
        player.place(y.start, y.world)
        for (const [item, n] of RULES.loadout) if (player.count(item) < n) player.give(item, n - player.count(item))
        opts.points.show(player)
    }
    function shown(player: Player): void {
        if (horde) player.ui.hud("horde:round", { round: horde.round, left: horde.left }, { at: "top" })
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
        for (const p of everyone()) p.ui.hud("horde:overrun", null)
        opts.wall.closeAll()
        for (const fn of begun) fn(y)

        opts.points.reset(everyone())
        horde = Horde({ yard: y, living: living, said: say })
        horde.on(() => { for (const p of everyone()) shown(p) })
        // each new round: the dead stand again at the start, and boards pay again
        let was = 0
        horde.on(round => {
            if (round === was) return
            was = round
            // (round 1: begin() has just readied everyone, and a revive lands next step: not twice)
            if (round === 1) return
            opts.points.round()
            for (const p of everyone()) if (p.hp === 0) ready(p)
        })
        for (const p of everyone()) ready(p)
        horde.start()
        console.log(`a match begins: the ${RULES.map} built, its start at ${y.start.join(", ")}`)
    }

    function end(): void {
        if (ending || !horde) return
        ending = true
        const reached = horde.round
        console.log(`overrun in round ${reached}, ${kills} killed`)
        horde.stop()
        opts.wall.closeAll()
        for (const p of everyone()) {
            const summary = { survived: Math.max(0, reached - 1), kills: kills, points: opts.points.of(p), next: RULES.nextMatch }
            p.ui.hud("horde:overrun", summary, { at: "crosshair" })
        }
        game.time.after({ seconds: RULES.nextMatch }, () => void begin())
    }

    return {
        get yard() { return yard },
        get horde() { return horde },
        get running() { return yard !== null },
        living: living,
        say: say,
        /** The first match: the arena stands with its start at `at` from now on. */
        found: async (world: World, at: Vec3): Promise<void> => {
            // a map that can't be built is said to whoever's here, not only the log: what stands is the last one built
            try {
                yard = Arena({ world: world, map: RULES.map, at: at })
                await begin()
            } catch (e) {
                const why = e instanceof Error ? e.message : String(e)
                for (const p of everyone()) p.tell(`The map can't be built, so the last one built still stands: ${why}`)
                throw e
            }
        },
        /** A player come to a match already running. */
        joined: (player: Player): void => {
            ready(player)
            shown(player)
        },
        end: end,
        killed: () => { kills++ },
        /** Told as each match begins, its yard just built: put what the yard offers here. */
        onBegin: (fn: (yard: ArenaT) => void): void => { begun.add(fn) },
        /** A prompt in this match's yard (gone with it), its refusal shown to whoever held it. */
        offer: (area: Area, e: Offer, fn: (player: Player) => void): void => {
            offers.push(yard!.world.prompt(area, e, player => {
                try {
                    fn(player)
                } catch (err) {
                    if (!(err instanceof Refused)) throw err
                    player.ui.toast(err.message)
                }
            }))
        },
    }
}

export type MatchT = ReturnType<typeof Match>
