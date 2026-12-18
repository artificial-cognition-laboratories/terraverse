// An admin's (sprints 186-187): the horde culled (a drop, later; for testing now), the wall opened anywhere, or
// the match ended as if overrun.
import type { MatchT } from "../match"
import type { WallT } from "../shop/wall"

export function Admin(opts: { match: MatchT; wall: WallT }) {
    const permission = "horde:admin"
    game.commands.create(["horde", "cull"], {
        description: "Kill every zombie on the map, paid to you",
        permission: permission,
        run({ player, reply }) {
            const { yard, horde } = opts.match
            if (!yard || !horde) throw new Refused("No match is running.")
            const ours = yard.world.bodies.near(yard.start, 96).filter(b => horde.ours(b))
            for (const b of ours) b.hurt(10000, player ? { by: player } : {})
            reply(`Culled ${ours.length}.`)
        },
    })
    game.commands.create(["horde", "shop"], {
        description: "Open the wall's panel, wherever you are",
        permission: permission,
        run({ player }) {
            if (!player) throw new Refused("Only a player can shop.")
            opts.wall.open(player)
        },
    })
    game.commands.create(["horde", "end"], {
        description: "End the match as if everyone fell",
        permission: permission,
        run({ reply }) {
            if (!opts.match.horde) throw new Refused("No match is running.")
            opts.match.end()
            reply("Overrun.")
        },
    })
}
