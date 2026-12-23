// The Warden (sprint 195): the first boss, a brute as big as they come with a boss's health, waiting in its lair
// out east. A hero who comes near sees its bar and wakes it; it goes for the nearest of them. Brought down, it pays
// all who fought it, and stands in its lair again some minutes later.
import { RULES } from "../rules"
import type { HeroesT } from "../hero"

const B = RULES.boss
const LAIR = 24 // m across

content.scenes.create("delve:lair", {
    ground: { block: "core:basalt", depth: 2, extent: { from: [0, 0], to: [LAIR, LAIR] } },
    clear: { up: 20, margin: 2 },
    layout(scene) {
        scene.paint({ from: [3, 3], to: [LAIR - 3, LAIR - 3], block: "core:gravel" })
        scene.mark("throne", { at: [LAIR / 2, LAIR / 2] })
        // standing stones round it, a gap between each
        for (const [x, z] of [[2, 2], [2, LAIR / 2], [2, LAIR - 2], [LAIR / 2, 2], [LAIR / 2, LAIR - 2], [LAIR - 2, 2], [LAIR - 2, LAIR / 2], [LAIR - 2, LAIR - 2]] as const)
            scene.blocks({ from: [x, 0, z], to: [x, 4, z], block: "core:basalt" })
    },
})

export function Boss(opts: { world: World; middle: Vec3; heroes: HeroesT }) {
    const at: Vec3 = [opts.middle[0] + B.out, opts.middle[1], opts.middle[2]]
    const lair = opts.world.scenes.place("delve:lair", [at[0] - LAIR / 2, opts.world.ground(at[0], at[2]), at[2] - LAIR / 2])
    let body: Body | null = null
    let down = false
    const fought = new Set<string>()
    const watching = new Set<string>()

    const near = (p: Vec3) => Math.hypot(p[0] - at[0], p[2] - at[2])

    function stand(): void {
        try {
            body = opts.world.bodies.spawn(B.species, lair.point("throne"), { genes: B.genes, hp: B.hp })
        } catch (e) {
            // no one's been out there: its lair's land isn't made. Tried again as someone comes.
            console.log(`delve: the Warden can't stand yet: ${(e as Error).message}`)
            return
        }
        body.hold()
        fought.clear()
    }

    function shown(player: Player, on: boolean): void {
        if (!on) {
            if (watching.delete(player.name)) player.ui.hud("delve:boss", null)
            return
        }
        watching.add(player.name)
        player.ui.hud("delve:boss", { name: B.name, hp: body?.alive ? body.hp : 0, hpMax: body?.alive ? body.hpMax : B.hp }, { at: "top" })
    }

    function look(): void {
        const players = game.players.list().filter(p => p.world.name === opts.world.name)
        const close = players.filter(p => p.hp > 0 && near(p.position) < B.sight)
        if (!down && (!body || !body.alive) && close.length > 0) stand()
        for (const p of players) shown(p, !!body?.alive && near(p.position) < B.sight * 1.5)
        if (!body?.alive) return
        let best: Player | null = null, d = Infinity
        for (const p of close) if (near(p.position) < d) { d = near(p.position); best = p }
        if (best) body.chase(best)
        else body.go(lair.point("throne"))
    }

    opts.world.bodies.on("hurt", e => {
        if (!body || e.body.id !== body.id) return
        if (e.player) fought.add(e.player.name)
        for (const name of watching) {
            const p = game.players.get(name as AccountName)
            if (p) shown(p, true)
        }
    })
    opts.world.bodies.on("died", e => {
        if (!body || e.body.id !== body.id) return
        body = null
        down = true
        game.announce(`${B.name} has fallen.`)
        for (const name of fought) {
            const p = game.players.get(name as AccountName)
            if (!p) continue
            const [lo, hi] = B.coins
            void opts.heroes.earn(p, { xp: B.xp, coins: lo + Math.floor(Math.random() * (hi - lo + 1)) })
        }
        for (const name of [...watching]) {
            const p = game.players.get(name as AccountName)
            if (p) shown(p, false)
        }
        game.time.after({ seconds: B.returns }, () => { down = false })
    })

    game.time.every({ seconds: 1 }, look)

    return {
        lair: at,
        /** The lair laid down: its land made first. */
        async build(): Promise<void> {
            await lair.build()
        },
    }
}

export type BossT = ReturnType<typeof Boss>
