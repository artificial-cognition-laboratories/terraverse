// A mod the check runs: content, timers, and a failing handler. Greeter builds on it.
content.blocks.create("hello:brick", { matter: "granite", texture: "brick.png" })
// a creature to drive (world.bodies): a calm bear, found nowhere wild
content.creatures.create("hello:biter", {"coat": {"back": "#5a3e2a", "belly": "#4e3524", "face": "#6a4a32", "feet": "#2a1e16", "legs": "#3e2a1e"}, "genes": {"antlers": 0.0, "build": 1.0, "ear_set": 0.6, "ears": 0.18, "flex": 0.35, "head": 0.3, "horn_curve": 0.0, "horn_set": 0.0, "horn_spread": 0.0, "horns": 0.0, "legs": 0.5, "length": 1.2, "neck": 0.3, "neck_set": 0.4, "paws": 0.3, "shoulder": 1.1, "slope": 0.04, "snout": 0.35, "sprawl": 0.0, "stance": 0.0, "tail": 0.05, "tail_girth": 0.04}, "individual": 0, "lives": {"biomes": [], "group": [1, 1]}, "plan": "quadruped", "preset": "bear", "temper": "calm"} as CreatureDef)
content.blocks.create("hello:lamp", { matter: "granite", texture: { top: "brick.png", sides: "brick.png" } })

export const greeting = (name: string) => `${mod.settings.greeting}, ${name}.`

console.log(`CHECK settings ${mod.name} ${mod.settings.greeting} loud=${mod.settings.loud}`)

let ticks = 0
game.time.every({ seconds: 0.5 }, () => { ticks++ })

game.time.after({ seconds: 1 }, () => {
    console.log(`CHECK after ${game.time.now.toFixed(1)} ticks=${ticks} players=${game.players.list().length}`)
    throw new Error("CHECK a handler that throws")
})

// A command, typed from the console by the check's Lua probe (apps/game/tests/probe)
game.commands.create("check", {
    description: "The check's command",
    args: { n: { type: "integer" }, text: { type: "string" } },
    run({ player, args, reply }) {
        reply(`CHECK command from ${player?.name ?? "console"}: ${args.n + 1} ${args.text}`)
    },
})

// The universe skipped forward, from the console: game time jumps by it, and the skip settles
game.commands.create("check_skip", {
    description: "The check's skip",
    async run({ reply }) {
        const before = game.time.now
        await game.time.skip({ hours: 1 })
        reply(`CHECK skipped ${Math.round(game.time.now - before)}`)
    },
})

// Kept across the sidecar's restart: the second load counts 2, and the ping set on the first comes due once
game.time.on("ping", ({ n }) => console.log(`CHECK ping ${n}`))
void mod.store.update("loads", n => (n ?? 0) + 1).then(n => {
    console.log(`CHECK loads ${n}`)
    if (n === 1) game.time.schedule("ping", { seconds: 2 }, { n: 7 })
})

// Paused, stepped three ticks, resumed: the clock moves only by the steps
game.commands.create("check_pause", {
    description: "The check's pause",
    async run({ reply }) {
        game.time.pause()
        const before = game.time.now
        await game.time.step(3)
        const moved = game.time.now - before
        game.time.resume()
        reply(`CHECK stepped ${moved > 0 && moved < 1 ? "a little" : moved}`)
    },
})

// Blocks on a live world: land made, filled, read, found, replaced; a guard set; placing heard
game.worlds.on("placed", ({ block }) => console.log(`CHECK placed ${block}`))
game.commands.create("check_bodies", {
    description: "The check's bodies",
    async run({ reply }) {
        const world = game.worlds.list()[0]!
        // a floor of its own to stand on (the check's world has no land)
        const floor = { min: [0, 0, 0], max: [10, 0, 10] } as const
        await world.load(floor)
        world.fill(floor, "hello:brick")
        const [x, y, z] = [3, 1, 3] as const
        const body = world.bodies.spawn("hello:biter", [x, y, z], { genes: { build: 99 } })
        let died = 0
        body.on("died", () => { died++ })
        body.go([x + 4, y, z + 4])
        const found = world.bodies.near([x, y, z], 4).some(b => b.id === body.id)
        const kept = body.genes()["build"]! < 99
        body.hurt(body.hpMax)
        game.time.after({ seconds: 0.5 }, () => {
            console.log(`CHECK bodies found=${found} kept=${kept} died=${died} alive=${body.alive}`)
        })
        reply("bodies")
    },
})

game.commands.create("check_prompt", {
    description: "The check's prompt",
    run({ reply }) {
        const world = game.worlds.list()[0]!
        const door = world.prompt({ min: [0, 1, 0], max: [1, 2, 0] }, { text: "Open the door", cost: 750, hold: 0.5 }, () => {})
        let empty = ""
        try {
            world.prompt({ min: [0, 1, 0], max: [1, 2, 0] }, { text: "" }, () => {})
        } catch (e) {
            empty = (e as { code?: string }).code ?? String(e)
        }
        door.remove()
        door.remove()
        console.log(`CHECK prompt made, removed; empty=${empty}`)
        reply("prompt")
    },
})

game.commands.create("check_matter", {
    description: "The check's matter",
    async run({ reply }) {
        const world = game.worlds.list()[0]!
        const at = [5, 0, 5] as const // (a brick of the bodies' floor)
        await world.load({ min: at, max: at })
        world.matter.setTemperature(at, 700)
        const hot = world.matter.temperature(at) > 600
        const water = content.substances.get("water").formula
        const refusal = (fn: () => void) => { try { fn(); return "none" } catch (e) { return (e as { code?: string }).code ?? String(e) } }
        const sound = refusal(() => world.sound("hello:nothing", at))
        const unknown = refusal(() => world.matter.put(at, "unobtainium", 1))
        console.log(`CHECK matter hot=${hot} water=${water} sound=${sound} unknown=${unknown} weather=${world.weather.at(at)}`)
        reply("matter")
    },
})

game.commands.create("check_copy", {
    description: "The check's copy and paste",
    async run({ reply }) {
        const world = game.worlds.list()[0]!
        const from = { min: [0, 0, 0], max: [10, 0, 10] } as const // (the bodies' floor)
        const to = { min: [20, 0, 0], max: [30, 0, 10] } as const
        await world.load(from)
        await world.load(to)
        world.set([2, 0, 2], "hello:lamp")
        const floor = world.copy(from)
        world.paste(floor, [20, 0, 0])
        const bricks = world.find(to, "hello:brick").length
        console.log(`CHECK copy palette=${floor.palette.length} bricks=${bricks} lamp=${world.get([22, 0, 2])}`)
        reply("copy")
    },
})

game.commands.create("check_lay", {
    description: "The check's shapes laid: a slab, and an arch's two piers and its curve",
    async run({ reply }) {
        const world = game.worlds.list()[0]!
        await world.load({ min: [40, 0, 40], max: [44, 3, 44] })
        const brick = art.block("hello:brick")
        // a slab: the lower half of [40, 0, 40]
        world.lay(shape.box({ at: [8, 4, 8], size: [16, 8, 16], material: brick }), [40, 0, 40])
        // an arch: a block three wide and two high, a half-round taken out of its middle
        const arch = shape.box({ at: [24, 16, 8], size: [48, 32, 16], material: brick })
            .cut(shape.cylinder({ at: [24, 8, 8], r: 8, h: 18, axis: "z", material: brick }))
        world.lay(arch, [40, 1, 42])
        reply(`CHECK lay slab=${world.get([40, 0, 40])} pier=${world.get([40, 1, 42])} crown=${world.get([41, 2, 42])}`)
    },
})

game.commands.create("check_blocks", {
    description: "The check's blocks",
    async run({ reply }) {
        const world = game.worlds.list()[0]!
        const area = { min: [0, 0, 0], max: [3, 1, 3] } as const
        await world.load(area)
        world.fill(area, "hello:brick")
        world.set([1, 1, 1], "hello:lamp")
        const bricks = world.find(area, "hello:brick").length
        world.replace(area, "hello:brick", "air")
        const lamp = world.get([1, 1, 1])
        let refused = ""
        try {
            world.fill({ min: [0, 0, 0], max: [64, 64, 64] }, "air")
        } catch (error) {
            refused = (error as { code?: string }).code ?? "?"
        }
        world.guard(area, { place: "anyone", reason: "CHECK guarded" })
        reply(`CHECK blocks ${world.name} bricks=${bricks} lamp=${lamp} left=${world.find(area, "air").length} big=${refused}`)
    },
})

// A player joined (check.sh's second run: a headless body, sprint 186): every verb on a real one.
game.players.on("join", async player => {
    const world = game.worlds.list()[0]!
    // a floor where they stand (a flat world has no land, and place() is for worlds terra made)
    const floor = { min: [-4, -1, -4], max: [4, -1, 4] } as const
    await world.load(floor)
    world.fill(floor, "hello:brick")
    await game.time.wait({ seconds: 1 })

    const over = player.give("greeter:token", 3)
    const taken = player.take("greeter:token", 1)
    console.log(`CHECK player items over=${over} taken=${taken} count=${player.count("greeter:token")} held=${player.held?.item}`)

    player.ui.hud("ui:counter", { label: "Points", value: 500 }, { at: "top-left" })
    player.ui.toast("Round 1")
    console.log("CHECK player hud shown")

    const heard: string[] = []
    game.players.on("hurt", e => { heard.push(`hurt ${e.damage}`) })
    game.players.on("died", () => { heard.push("died") })
    const full = player.hp
    player.hurt(3)
    await game.time.wait({ seconds: 0.3 })
    console.log(`CHECK player hp ${full}-3=${player.hp} heard=${heard.join(",")}`)
    player.hurt(1000)
    await game.time.wait({ seconds: 0.3 })
    const dead = player.hp // (a headless body stands again as soon as it dies)
    player.revive()
    await game.time.wait({ seconds: 0.3 })
    console.log(`CHECK player died hp=${dead} heard=${heard.join(",")} revived=${player.hp === player.hpMax}`)

    // a creature sent after them strikes (the calm biter, told to chase: a mod's word overrides its temper)
    const struck = Promise.race([
        new Promise<boolean>(done => game.players.on("hurt", e => { if (e.body) done(true) })),
        game.time.wait({ seconds: 8 }).then(() => false),
    ])
    const [px, py, pz] = player.position
    const biter = world.bodies.spawn("hello:biter", [px + 2, py, pz])
    biter.chase(player)
    console.log(`CHECK player struck by a creature=${await struck}`)
    biter.remove()
    player.revive()

    // a prompt round their head: whichever way they look, they look at it
    const [x, y, z] = player.position
    world.prompt({ min: [Math.floor(x) - 1, Math.floor(y), Math.floor(z) - 1], max: [Math.floor(x) + 1, Math.floor(y) + 2, Math.floor(z) + 1] },
        { text: "Check", cost: 10 }, used => console.log(`CHECK prompt used by ${used.name}`))
    console.log("CHECK prompt ready")
})
