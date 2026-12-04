// /tp: put someone somewhere. An admin's tool, as Minecraft's is an operator's: getting between
// places in play is the game's (distance is real), so it's behind commands:tp.
//
//   /tp <x> <y> <z>          you, to a place (~ is where you are: ~ ~10 ~ is ten up)
//   /tp <x> <z>              you, to the ground there
//   /tp <player>             you, to them
//   /tp spawn                you, to the world's spawn
//   /tp <who> <any of those> someone else
//
// Coordinates are blocks, as the debug readout shows them, and ~ counts from whoever's moved.

const USAGE = "/tp <x> [<y>] <z>, /tp <player>, /tp spawn, or any of them after a player's name to move them"

game.commands.create("tp", {
    description: "Put yourself, or someone, at a place, a player or the spawn",
    args: {
        to: {
            type: "string",
            description: "x y z, x z (the ground there), a player, or spawn; a player's name first moves them",
            suggest: [
                { value: "spawn", description: "The world's spawn" },
                { value: "~", description: "Where you are, as a coordinate: ~ ~10 ~ is ten blocks up" },
            ],
        },
    },
    permission: "commands:tp",
    run({ player, args, reply }) {
        const words = args.to.trim().split(/\s+/)
        // a player's name first, and something after it, moves them; else it's whoever typed it
        const named = words.length > 1 ? game.players.get(words[0]!) : undefined
        const who = named ?? player
        if (!who) throw new Refused(`The console isn't anywhere to be moved: name who, as /tp <who> <where>. ${USAGE}`)
        const where = named ? words.slice(1) : words
        const { pos, said } = destination(who, where)
        who.place(pos)
        if (who !== player) who.tell(`${player?.name ?? "The server"} moved you to ${said}.`)
        reply(`${who === player ? "You" : who.name} to ${said}.`)
    },
})

/** Where `where` names, for `who`: the place, and how to say it. */
function destination(who: Player, where: readonly string[]): { pos: Vec3; said: string } {
    if (where.length === 1 && where[0] === "spawn") {
        const pos = who.world.spawn
        return { pos: pos, said: `the spawn (${shown(pos)})` }
    }
    if (where.length === 1) {
        const them = game.players.get(where[0]!)
        if (!them) throw new Refused(`Nobody called ${where[0]} is here. ${USAGE}`)
        if (them === who) throw new Refused("That's where they are.")
        return { pos: them.position, said: them.name }
    }
    if (where.length === 3) {
        const here = who.position
        const pos = [axis(where[0]!, here[0]), axis(where[1]!, here[1]), axis(where[2]!, here[2])] as const
        return { pos: pos, said: shown(pos) }
    }
    if (where.length === 2) {
        const here = who.position
        const x = axis(where[0]!, here[0]), z = axis(where[1]!, here[2])
        const pos = [x, ground(who.world, x, z), z] as const
        return { pos: pos, said: `the ground at ${shown(pos)}` }
    }
    throw new Refused(USAGE)
}

/** One coordinate: a number, or ~ (and an offset) from `from`. */
function axis(word: string, from: number): number {
    const relative = word.startsWith("~")
    const rest = relative ? word.slice(1) : word
    const n = rest === "" && relative ? 0 : Number(rest)
    if (rest !== "" && !/^[-+]?\d+(\.\d+)?$/.test(rest) || !Number.isFinite(n))
        throw new Refused(`A coordinate is a number, or ~ for where they are (~5 is five on), not ${word}. ${USAGE}`)
    return relative ? from + n : n
}

/** Where one stands on a column of their world, refused for one that isn't. */
function ground(world: World, x: number, z: number): number {
    try {
        return world.ground(x, z)
    } catch (e) {
        if ((e as { code?: string }).code !== "WRONG_WORLD") throw e
        throw new Refused(`${shown([x, 0, z], false)} isn't on ${world.name}: a seam between its tiles, or another world's ground.`)
    }
}

/** "120 64 -30", or "120 -30" without its height. */
function shown(pos: Vec3, height = true): string {
    const r = (n: number) => String(Math.round(n * 10) / 10)
    return height ? `${r(pos[0])} ${r(pos[1])} ${r(pos[2])}` : `${r(pos[0])} ${r(pos[2])}`
}
