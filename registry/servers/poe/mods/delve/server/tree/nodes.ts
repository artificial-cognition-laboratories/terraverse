// The passive tree (sprint 195): five branches out from the centre, each a trunk, a notable, then a fork into two
// paths each ending in a keystone; the branches' outer ends are joined, so a build can cross from one to the next.
// Laid out here, once, as data: positions on a plane round the centre (0, 0), links both ways. The panel draws what
// it's sent; the server decides each point spent.

export type NodeKind = "start" | "small" | "notable" | "keystone"
export type TreeNode = {
    id: string
    kind: NodeKind
    name: string
    /** What it gives, a line each. */
    says: readonly string[]
    /** Its branch, for colour: the start's is "". */
    branch: string
    x: number
    y: number
}
export type Tree = { nodes: readonly TreeNode[]; links: readonly (readonly [string, string])[] }

type Path = { smalls: readonly string[][]; notable: { name: string; says: string[] }; keystone: { name: string; says: string[] } }
type Branch = {
    id: string
    name: string
    trunk: readonly string[][]
    notable: { name: string; says: string[] }
    left: Path
    right: Path
}

const BRANCHES: readonly Branch[] = [
    {
        id: "might", name: "Might",
        trunk: [["+8 life"], ["+6% melee damage"], ["+8 life"]],
        notable: { name: "Iron Grip", says: ["+15% melee damage", "+10% knockback"] },
        left: {
            smalls: [["+5% melee damage"], ["+10% stun"], ["+5% melee damage"]],
            notable: { name: "Skullsplitter", says: ["+25% damage to the head", "Hits stagger"] },
            keystone: { name: "Juggernaut", says: ["Can't be knocked back", "−15% movement speed"] },
        },
        right: {
            smalls: [["+8 life"], ["+1 life a second"], ["+8 life"]],
            notable: { name: "Blood of Stone", says: ["+30 life", "+2 life a second"] },
            keystone: { name: "Bloodrage", says: ["Damage rises as life falls", "No life from flasks"] },
        },
    },
    {
        id: "grace", name: "Grace",
        trunk: [["+4% movement speed"], ["+6% attack speed"], ["+4% evade"]],
        notable: { name: "Fleetfoot", says: ["+10% movement speed", "Sprint costs less"] },
        left: {
            smalls: [["+6% projectile damage"], ["+5% range"], ["+6% projectile damage"]],
            notable: { name: "Deadeye", says: ["+30% damage to the head", "Steadier aim"] },
            keystone: { name: "Point Blank", says: ["Near shots hit harder, far ones softer"] },
        },
        right: {
            smalls: [["+5% evade"], ["+4% movement speed"], ["+5% evade"]],
            notable: { name: "Wind Dancer", says: ["+20% evade while moving"] },
            keystone: { name: "Phase Step", says: ["A dash through enemies", "−20% life"] },
        },
    },
    {
        id: "arcana", name: "Arcana",
        trunk: [["+10 mana"], ["+8% spell damage"], ["+10 mana"]],
        notable: { name: "Wellspring", says: ["+30 mana", "+20% mana regeneration"] },
        left: {
            smalls: [["+8% fire damage"], ["+10% burn"], ["+8% fire damage"]],
            notable: { name: "Kindled Soul", says: ["Fire spells spread further", "+20% fire damage"] },
            keystone: { name: "Pyromancer", says: ["Fire spells cost life, not mana"] },
        },
        right: {
            smalls: [["+8% cold damage"], ["+10% chill"], ["+8% cold damage"]],
            notable: { name: "Winter's Heart", says: ["Frozen enemies take +25% damage"] },
            keystone: { name: "Stillness", says: ["Spells cast faster standing still", "Slower moving"] },
        },
    },
    {
        id: "bulwark", name: "Bulwark",
        trunk: [["+6% armour"], ["+8 life"], ["+6% armour"]],
        notable: { name: "Shieldwall", says: ["+20% armour", "−10% damage taken from the front"] },
        left: {
            smalls: [["+5% fire resistance"], ["+5% cold resistance"], ["+5% shock resistance"]],
            notable: { name: "Weathered", says: ["+12% to all resistances"] },
            keystone: { name: "Unbroken", says: ["Every hit is capped at a fifth of your life"] },
        },
        right: {
            smalls: [["+6% armour"], ["+10% block"], ["+6% armour"]],
            notable: { name: "Bastion", says: ["Blocking restores 3 life"] },
            keystone: { name: "Iron Will", says: ["Armour also guards against spells", "−20% mana"] },
        },
    },
    {
        id: "wilds", name: "Wilds",
        trunk: [["+10% coin found"], ["+6% XP"], ["+10% coin found"]],
        notable: { name: "Scavenger", says: ["+25% coin found", "Flasks fill faster"] },
        left: {
            smalls: [["+1 flask charge"], ["+10% flask effect"], ["+1 flask charge"]],
            notable: { name: "Alchemist", says: ["Flasks also heal mana"] },
            keystone: { name: "Plaguebearer", says: ["Kills poison what's near them"] },
        },
        right: {
            smalls: [["+6% XP"], ["+5% damage to beasts"], ["+6% XP"]],
            notable: { name: "Hunter's Mark", says: ["Marked foes take +15% damage"] },
            keystone: { name: "Lone Wolf", says: ["+30% damage with no ally near", "No help from allies"] },
        },
    },
]

// The plane, in px at full zoom: the trunk out from the start, the branch's notable, then a wheel each side (smalls
// round a notable, as Path of Exile clusters them), a keystone past each wheel, and bridges joining one branch's
// wheel to the next one's, so the whole makes a ring a build can travel.
const TRUNK = [84, 148, 212] as const
const NOTABLE = 290
const WHEEL = { r: 440, spread: 0.3, size: 64, count: 6 } as const
const KEYSTONE = { r: 580, spread: 0.24 } as const
const BRIDGE = 2 // smalls between one branch's wheel and the next
const CLEAR = 0.24 // rad a bridge keeps from either wheel's middle
const BRIDGE_SAYS = [["+6 life"], ["+4 mana"]] as const

/** The whole tree, laid out. */
export const TREE: Tree = layout()

function layout(): Tree {
    const nodes: TreeNode[] = [{ id: "start", kind: "start", name: "The Exile", says: ["Where every build begins"], branch: "", x: 0, y: 0 }]
    const links: [string, string][] = []
    const polar = (a: number, r: number): [number, number] => [Math.round(Math.cos(a) * r), Math.round(Math.sin(a) * r)]
    const wheels: { ring: TreeNode[]; angle: number }[][] = []
    const step = 2 * Math.PI / BRANCHES.length
    BRANCHES.forEach((b, i) => {
        const angle = -Math.PI / 2 + i * step
        const add = (id: string, kind: NodeKind, name: string, says: readonly string[], pos: [number, number]): TreeNode => {
            const n: TreeNode = { id: id, kind: kind, name: name, says: says, branch: b.id, x: pos[0], y: pos[1] }
            nodes.push(n)
            return n
        }
        let last = "start"
        b.trunk.forEach((says, k) => {
            const id = `${b.id}.t${k}`
            add(id, "small", b.name, says, polar(angle, TRUNK[k]!))
            links.push([last, id])
            last = id
        })
        const notable = add(`${b.id}.n`, "notable", b.notable.name, b.notable.says, polar(angle, NOTABLE))
        links.push([last, notable.id])
        const sides: { ring: TreeNode[]; angle: number }[] = []
        for (const [side, path, off] of [["l", b.left, -1], ["r", b.right, 1]] as const) {
            const a = angle + off * WHEEL.spread
            const [cx, cy] = polar(a, WHEEL.r)
            const centre = add(`${b.id}.${side}n`, "notable", path.notable.name, path.notable.says, [cx, cy])
            // the wheel: its first small faces the start, its fourth faces out
            const ring = Array.from({ length: WHEEL.count }, (_, k) => {
                const phi = a + Math.PI + k * (2 * Math.PI / WHEEL.count)
                return add(`${b.id}.${side}${k}`, "small", b.name, path.smalls[k % path.smalls.length]!,
                    [Math.round(cx + Math.cos(phi) * WHEEL.size), Math.round(cy + Math.sin(phi) * WHEEL.size)])
            })
            ring.forEach((n, k) => links.push([n.id, ring[(k + 1) % ring.length]!.id]))
            links.push([notable.id, ring[0]!.id])
            links.push([ring[3]!.id, centre.id])
            const key = add(`${b.id}.${side}k`, "keystone", path.keystone.name, path.keystone.says, polar(angle + off * KEYSTONE.spread, KEYSTONE.r))
            links.push([ring[3]!.id, key.id])
            sides.push({ ring: ring, angle: a })
        }
        wheels.push(sides)
    })
    // bridges: from each branch's right wheel to the next branch's left one, along an arc
    const nearest = (ring: TreeNode[], x: number, y: number) =>
        ring.reduce((best, n) => (Math.hypot(n.x - x, n.y - y) < Math.hypot(best.x - x, best.y - y) ? n : best))
    wheels.forEach((sides, i) => {
        const from = sides[1]!, to = wheels[(i + 1) % wheels.length]![0]!
        let span = to.angle - from.angle
        if (span < 0) span += 2 * Math.PI
        const r = WHEEL.r
        const chain: TreeNode[] = []
        for (let k = 1; k <= BRIDGE; k++) {
            const a = from.angle + CLEAR + (span - 2 * CLEAR) * ((k - 1) / Math.max(BRIDGE - 1, 1))
            const n: TreeNode = { id: `bridge${i}.${k}`, kind: "small", name: "Crossing", says: BRIDGE_SAYS[k - 1]!, branch: "", x: polar(a, r)[0], y: polar(a, r)[1] }
            nodes.push(n)
            chain.push(n)
        }
        links.push([nearest(from.ring, chain[0]!.x, chain[0]!.y).id, chain[0]!.id])
        for (let k = 1; k < chain.length; k++) links.push([chain[k - 1]!.id, chain[k]!.id])
        const end = chain[chain.length - 1]!
        links.push([end.id, nearest(to.ring, end.x, end.y).id])
    })
    return { nodes: nodes, links: links }
}

/** The branches' names and ids, in order round the tree. */
export const BRANCH_NAMES = BRANCHES.map(b => ({ id: b.id, name: b.name }))
