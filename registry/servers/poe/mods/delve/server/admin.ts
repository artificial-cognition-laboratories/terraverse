// An admin's (sprint 196): to test a raid without walking the wilds. Go to the nearest camp, kill its people as if
// by your hand, and open its chest as if you'd held F at it.
import type { BuildT } from "./build"
import type { CampsT } from "./camps"
import type { ShopsT } from "./town/shops"

export function Admin(opts: { camps: () => CampsT | null; build: BuildT; shops: ShopsT }) {
    const permission = "delve:admin"
    const camp = (player: Player | undefined) => {
        if (!player) throw new Refused("Only a player can.")
        const c = opts.camps()?.nearest(player.position)
        if (!c) throw new Refused("No camp is left untaken.")
        return { player: player, c: c }
    }
    game.commands.create(["delve", "camp"], {
        description: "Go to the nearest camp the town doesn't hold, at its edge",
        permission: permission,
        run({ player, reply }) {
            const { player: p, c } = camp(player)
            const at: Vec3 = [c.at[0], c.at[1] + 2, c.at[2] + 20]
            p.place(at, p.world)
            reply(`At ${c.name}.`)
        },
    })
    game.commands.create(["delve", "cull"], {
        description: "Kill the nearest camp's people, by your hand",
        permission: permission,
        run({ player, reply }) {
            const { player: p, c } = camp(player)
            for (const b of c.bodies) b.hurt(100000, { by: p })
            reply(`Culled ${c.bodies.length} at ${c.name}.`)
        },
    })
    game.commands.create(["delve", "shop"], {
        description: "Open a shop wherever you are: forge, armourer or apothecary",
        permission: permission,
        args: { which: { type: "string" } },
        run({ player, args }) {
            if (!player) throw new Refused("Only a player can shop.")
            const shop = opts.shops[args.which as keyof ShopsT]
            if (!shop) throw new Refused("forge, armourer or apothecary")
            shop.open(player)
        },
    })
    game.commands.create(["delve", "stats"], {
        description: "Say what your build makes of you",
        permission: permission,
        run({ player, reply }) {
            if (!player) throw new Refused("Only a player has stats.")
            const g = opts.build.of(player)
            reply(`life ${player.hp}/${player.hpMax}, armour ${g.armourPct}%, worn ${Object.values(player.worn()).filter(Boolean).length}`)
        },
    })
    game.commands.create(["delve", "open"], {
        description: "Open the nearest camp's chest",
        permission: permission,
        async run({ player }) {
            const { player: p, c } = camp(player)
            await c.open(p)
        },
    })
}
