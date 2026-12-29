// What a creature leaves (sprint 203), and what hides become: tanned with a log's bark into leather, and leather
// hardened in a kiln. Here rather than in the materials mod, so a world with creatures always has what they leave.
export {}

const hideLook = art.of("leather", { base: ["#6a4c34", "#8a6a4a", "#a88762", "#c0a27c", "#d2b894"], pattern: { blotch: 0.5 } })
// (feather and horn are keratin: a protein)
const feather = art.material({ matter: "protein", base: ["#6e6a64", "#96928a", "#bcb8ae", "#dcd8ce", "#f0ede4"], pattern: { grain: { along: "x", scale: 1, wobble: 0.4, lines: 0.3 } } })
const quill = art.material({ matter: "protein", base: ["#a89c80", "#cabfa2", "#e4dcc4"] })
const horn = art.material({ matter: "protein", base: ["#2e261e", "#4c4032", "#6e5e48", "#948064", "#b8a486"], rough: 0.4, pattern: { grain: { along: "y", scale: 1.6, wobble: 0.3, lines: 0.4 } } })

/** A skin laid flat: its neck at the top, four legs splayed, drawn in at the waist. */
const skin = (m: ArtMaterial) => shape.prism({
    points: [[6.6, 15], [9.4, 15], [10, 12.8], [13.6, 14], [14.2, 11.6], [11.8, 10], [11.6, 6.4], [14.4, 4.4], [13.4, 2.2], [9.8, 3.6], [8, 1.6], [6.2, 3.6], [2.6, 2.2], [1.6, 4.4], [4.4, 6.4], [4.2, 10], [1.8, 11.6], [2.4, 14], [6, 12.8]],
    depth: 1, bevel: 0.4, material: m,
})
/** A tanned piece rolled up, tied round the middle. */
const roll = (m: ArtMaterial, tie: ArtMaterial) => shape.union(
    shape.cylinder({ at: [8, 7, 8], r: 3.6, h: 12, axis: "x", material: m }),
    shape.box({ at: [8, 3.2, 10], size: [12, 1.2, 6], bevel: 0.3, material: m }),
    shape.cylinder({ at: [8, 7, 8], r: 4, h: 1.4, axis: "x", material: tie }),
)
/** A thick plate, moulded hard, its edge raised. */
const plate = (m: ArtMaterial) => shape.union(
    shape.prism({ points: [[3, 13], [8, 14.4], [13, 13], [13.4, 6], [8, 1.8], [2.6, 6]], depth: 1.8, bevel: 0.7, material: m }),
    shape.prism({ points: [[5, 11.4], [8, 12.4], [11, 11.4], [11.2, 6.8], [8, 4.2], [4.8, 6.8]], depth: 2.8, bevel: 0.8, material: m }),
)

const fleece = art.of("wool", { pattern: { blotch: 0.8, speck: 0.08 } })
const long = art.of("bone")
const ITEMS: Record<string, { name: string; shape: Shape; tags?: readonly string[]; iso?: boolean }> = {
    hide: { name: "Hide", shape: skin(hideLook), tags: ["hide"] },
    fur: { name: "Fur", shape: skin(art.of("fur")), tags: ["fur"] },
    wool: {
        name: "Wool", iso: true, tags: ["wool"],
        shape: shape.union(...([[5.5, 4.5, 7, 3.4], [10.5, 4.5, 8, 3.6], [8, 4, 11, 3.2], [8, 7.6, 8, 3.6], [6, 7, 9.6, 2.6], [10.4, 7.4, 6, 2.4]] as const)
            .map(([x, y, z, r]) => shape.sphere({ at: [x, y, z], r: r, material: fleece }))),
    },
    feather: {
        name: "Feather", tags: ["feather"],
        shape: shape.union(
            shape.capsule({ from: [8, 0.6], to: [8, 14], r: 0.45, r2: 0.25, material: quill }),
            shape.prism({ points: [[8, 15.8], [10, 13], [10.6, 9], [9.6, 5], [8, 4], [6, 5.6], [5.6, 9.4], [6.4, 13.4]], depth: 0.6, bevel: 0.25, material: feather }),
        ).turn(-35),
    },
    bone: {
        name: "Bone", tags: ["bone"],
        shape: shape.union(
            shape.capsule({ from: [8, 3], to: [8, 13], r: 1.1, material: long }),
            ...([[6.9, 2.4], [9.1, 2.4], [6.9, 13.6], [9.1, 13.6]] as const).map(([x, y]) => shape.sphere({ at: [x, y], r: 1.6, material: long })),
        ).turn(-40),
    },
    horn: {
        name: "Horn", tags: ["horn"],
        shape: shape.union(
            shape.capsule({ from: [4.4, 3.4], to: [8.4, 5], r: 2.3, r2: 1.9, material: horn }),
            shape.capsule({ from: [8.4, 5], to: [11.2, 8.4], r: 1.9, r2: 1.3, material: horn }),
            shape.capsule({ from: [11.2, 8.4], to: [11.8, 13.6], r: 1.3, r2: 0.35, material: horn }),
        ),
    },
    leather: { name: "Leather", iso: true, shape: roll(art.of("leather"), hideLook), tags: ["leather"] },
    hardened_leather: { name: "Hardened leather", shape: plate(art.of("hardened_leather")) },
}
for (const [id, i] of Object.entries(ITEMS))
    content.items.create(`fauna:${id}`, { description: i.name, shape: i.shape, ...(i.iso ? { icon: art.icon(i.shape, { view: "iso" }) } : {}), ...(i.tags ? { tags: i.tags } : {}) })

content.recipes.create({ makes: "fauna:leather", count: 2, from: ["fauna:hide", "fauna:hide", "tag:log"] })
content.recipes.fire({ from: "fauna:leather", makes: "fauna:hardened_leather", seconds: 10, at: "kiln" })
