// The Store (sprints 186-187): its steel door bought open, letting the horde in by its windows too, and the wall
// inside, whose panel sells the shotgun and its shells: opened there, or anywhere by G.
import type { MatchT } from "../match"
import { RULES } from "../rules"
import type { PointsT } from "../shop/points"
import type { WallT } from "../shop/wall"

export function Store(opts: { match: MatchT; points: PointsT; wall: WallT }) {
    // G opens the wall anywhere: the shop's key, in place of the wiki's
    game.keys.take("wiki", { label: "Shop" }, player => opts.wall.open(player))
    opts.match.onBegin(yard => {
        if (yard.door) opts.match.offer(yard.door, { text: "Hold F: open the door", cost: RULES.price.door, hold: 0.5 }, player => {
            opts.points.spend(player, RULES.price.door)
            yard.openDoor()
            opts.match.horde?.open("store")
            opts.match.say(`${player.name} opened the Store.`)
        })
        opts.match.offer(yard.gun, { text: "Hold F: the wall", hold: 0.3 }, player => opts.wall.open(player))
    })
}
