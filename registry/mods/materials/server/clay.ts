// Clay (sprint 201): dug, in lumps, moulded into bricks and fired in a kiln (@terraverse/stations says what burns there).
const box = (at: ShapeVec, size: ShapeVec, material: ArtMaterial) => shape.box({ at: at, size: size, material: material })

export const rawClay = art.material({ matter: "kaolinite", base: ["#8a8478", "#968f82", "#a29b8d", "#aca596"], pattern: { blotch: 0.3 } })
export const fired = art.material({ matter: "terracotta", base: ["#9a5a3a", "#a8664a", "#b47252", "#be7c5a"], pattern: { blotch: 0.2 } })
content.items.create("materials:clay_lump", {
    description: "Clay lump",
    shape: shape.union(box([8, 3, 8], [7, 5, 6], rawClay), box([7, 6, 8], [4, 2, 4], rawClay)),
})
content.recipes.create({ makes: "materials:clay_lump", count: 4, from: ["core:clay"] })
// a brick: moulded from clay, fired in a kiln; four make a block of brick
content.items.create("materials:clay_brick", { description: "Clay brick (unfired)", shape: box([8, 2.5, 8], [10, 4, 5], rawClay) })
content.items.create("materials:fired_brick", { description: "Brick", shape: box([8, 2.5, 8], [10, 4, 5], fired) })
content.recipes.create({ makes: "materials:clay_brick", count: 2, pattern: ["cc"], key: { c: "materials:clay_lump" } })
content.recipes.create({ makes: "materials:brick", pattern: ["bb", "bb"], key: { b: "materials:fired_brick" } })
content.recipes.fire({ from: "materials:clay_brick", makes: "materials:fired_brick", seconds: 10, at: "kiln" })
