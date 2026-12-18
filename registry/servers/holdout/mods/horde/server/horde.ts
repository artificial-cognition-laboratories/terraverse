// The horde (sprint 186): rounds of the undead. Each round more of them, a few at a time from the windows of the
// rooms that are open, each going for the nearest player still standing and breaking the boards to get in. A
// round ends when its last one dies; a breather, then the next.
import type { Room, YardT } from "./yard"

const FIRST = 6, MORE = 3      // zombies in round n: FIRST + MORE × (n − 1)
const AT_ONCE = 12             // the most alive at once
const EVERY = 1.5              // s between one coming and the next
const BREATHER = 15            // s between rounds
const RETARGET = 3             // s: how often each looks again for the nearest
const GHOULS_FROM = 4          // the round ghouls start coming in, a few of them

export function Horde(opts: { yard: YardT; living: () => readonly Player[]; said: (text: string) => void }) {
    const world = opts.yard.world
    const alive = new Map<number, Body>() // by id: an event hands back its own Body
    const open = new Set<Room>(["yard"])
    let round = 0, toCome = 0, left = 0
    let stops: (() => void)[] = []
    const changed = new Set<(round: number, left: number) => void>()
    const tell = () => { for (const fn of changed) fn(round, left) }

    // the nearest standing player, by the ground between
    function nearest(from: Vec3): Player | null {
        let best: Player | null = null, d = Infinity
        for (const p of opts.living()) {
            const [x, , z] = p.position
            const e = Math.hypot(x - from[0], z - from[2])
            if (e < d) { d = e; best = p }
        }
        return best
    }
    function come(): void {
        if (toCome === 0 || alive.size >= AT_ONCE) return
        const windows = opts.yard.windows.filter(w => open.has(w.room))
        const win = windows[Math.floor(Math.random() * windows.length)]!
        const species = round >= GHOULS_FROM && Math.random() < 0.2 ? "fauna:ghoul" : "fauna:zombie"
        let body: Body
        try {
            body = world.bodies.spawn(species, win.outside)
        } catch (e) {
            console.log(`a zombie couldn't come at ${win.outside.join(", ")}: ${(e as Error).message}`)
            return
        }
        toCome--
        alive.set(body.id, body)
        const target = nearest(body.position)
        if (target) body.chase(target, { breaks: true })
    }
    function retarget(): void {
        for (const [id, body] of alive) {
            if (!body.alive) { alive.delete(id); continue }
            const target = nearest(body.position)
            if (target) body.chase(target, { breaks: true })
            else body.hold()
        }
    }
    // a timer that the match's end takes with it
    function later(seconds: number, fn: () => void): void {
        stops.push(game.time.after({ seconds: seconds }, fn))
    }
    function next(): void {
        round++
        toCome = FIRST + MORE * (round - 1)
        left = toCome
        console.log(`round ${round}: ${toCome} coming`)
        opts.said(`Round ${round}`)
        tell()
    }

    return {
        get round() { return round },
        get left() { return left },
        /** Told when the round or what's left of it changes. */
        on: (fn: (round: number, left: number) => void): Disposer => { changed.add(fn); return () => changed.delete(fn) },
        /** The first round, after a moment to get ready. */
        start: (): void => {
            round = 0
            open.clear()
            open.add("yard")
            stops = [
                game.time.every({ seconds: EVERY }, come),
                game.time.every({ seconds: RETARGET }, retarget),
            ]
            later(5, next)
        },
        /** A room's windows let them in from now. */
        open: (room: Room) => { open.add(room) },
        /** One of ours died: counted, and the round over once it was the last. → whether it was ours. */
        died: (body: Body): boolean => {
            if (!alive.delete(body.id)) return false
            left--
            tell()
            if (left === 0 && toCome === 0) {
                opts.said(`Round ${round} survived. ${BREATHER} s.`)
                later(BREATHER, next)
            }
            return true
        },
        ours: (body: Body) => alive.has(body.id),
        /** All gone, and nothing more coming. */
        stop: (): void => {
            for (const stop of stops) stop()
            stops = []
            for (const body of alive.values()) if (body.alive) body.remove()
            alive.clear()
            toCome = 0
            left = 0
        },
    }
}

export type HordeT = ReturnType<typeof Horde>
