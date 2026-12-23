// The passives (sprint 195): the tree on G, each hero's points spent on it. A node is taken only beside one already
// taken, while points are left; a reset gives them all back. What each node gives isn't wired into the game yet:
// the panel says so.
import type { HeroesT } from "../hero"
import { TREE, BRANCH_NAMES } from "./nodes"

/** Whether nodes may be taken yet: not till what they give is real. */
const OPEN = false
const BY_ID = new Map(TREE.nodes.map(n => [n.id, n]))
const NEXT = new Map<string, string[]>()
for (const [a, b] of TREE.links) {
    NEXT.set(a, [...(NEXT.get(a) ?? []), b])
    NEXT.set(b, [...(NEXT.get(b) ?? []), a])
}

export function Passives(opts: { heroes: HeroesT }) {
    const open = new Map<string, Panel<{ take: [id: string]; reset: [] }>>()
    const props = (player: Player) => ({
        nodes: TREE.nodes,
        links: TREE.links,
        branches: BRANCH_NAMES,
        taken: opts.heroes.tree(player),
        points: opts.heroes.points(player),
        level: opts.heroes.level(player),
        /** Taking nodes waits on what they give being real: the tree's laid out, every node shown shut. */
        open: OPEN,
    })

    async function take(player: Player, id: string): Promise<void> {
        if (!OPEN) throw new Refused("The passives open once what they give is in the game.")
        const node = BY_ID.get(id)
        if (!node) throw new Refused("No such passive.")
        const taken = opts.heroes.tree(player)
        if (taken.includes(id)) throw new Refused("Already yours.")
        if (!(NEXT.get(id) ?? []).some(n => taken.includes(n))) throw new Refused("Take one beside it first.")
        if (opts.heroes.points(player) < 1) throw new Refused("No points left: they come with levels.")
        await opts.heroes.setTree(player, [...taken, id])
    }

    opts.heroes.onChange(player => open.get(player.name)?.update(props(player)))

    return {
        open(player: Player): void {
            if (open.has(player.name)) return
            const panel = player.ui.open("delve:tree", props(player), { title: "Passive skills", frame: "bare" })
            panel.on("take", id => take(player, id))
            panel.on("reset", () => opts.heroes.setTree(player, ["start"]))
            panel.on("close", () => { open.delete(player.name) })
            open.set(player.name, panel)
        },
    }
}

export type PassivesT = ReturnType<typeof Passives>
