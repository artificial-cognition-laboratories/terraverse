// The passives (sprint 195): the tree on G, each hero's points spent on it. A node is taken only beside one already
// taken, while points are left; a reset gives them all back. What each gives is the hero's build (../build); a line
// it doesn't read yet the panel shows as coming.
import type { HeroesT } from "../hero"
import { read } from "../build/grants"
import { TREE, BRANCH_NAMES } from "./nodes"

/** Whether nodes may be taken. */
const OPEN = true
/** Each node's lines no grant reads yet. */
const SOON = Object.fromEntries(TREE.nodes.map(n => [n.id, n.says.filter(l => read(l) === null)]))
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
        open: OPEN,
        soon: SOON,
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
