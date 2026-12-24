// A camp's own blocks and effects (sprint 196): tent hide, the banners (the camp's, and the town's once it's
// claimed), the loot chest, the fire's smoke and the chest's burst. Drawn from code, made once at load.

const HIDE = { k: "#3a2a1c", d: "#5a4128", m: "#7a5a38", l: "#9a7a52" } as const
const FROST = { k: "#0e1a2a", d: "#1c3450", m: "#2e5680", l: "#7fb2e0", w: "#e8f2fa" } as const
const TOWN = { k: "#2a1c08", d: "#7a5414", m: "#c9962e", l: "#f0cf6a", r: "#8a1e1e" } as const
const CHEST = { k: "#1e140c", d: "#4a3018", m: "#6e4824", l: "#8e6232", g: "#c9962e", i: "#2c2e33" } as const

export function Look() {
    const hide = content.blocks.create("delve:hide", {
        description: "Tent hide",
        matter: "wood", share: 0.3,
        texture: art.texture({ palette: HIDE, layers: [{ noise: ["d", "m", "l"], scale: 3, seed: 7 }, { grain: ["k", "d"], along: "x", seed: 3 }] }),
    })
    const banner = (name: `delve:${string}`, description: string, palette: Record<string, string>, rows: string[]) =>
        content.blocks.create(name, {
            description: description,
            matter: "wood", share: 0.05, solid: false,
            texture: { sides: art.texture({ palette: palette, rows: rows }), top: art.texture({ palette: palette, layers: [{ fill: "k" }] }), bottom: art.texture({ palette: palette, layers: [{ fill: "k" }] }) },
            box: [7, 0, 2, 9, 16, 14],
        })
    // the camp's: a white claw on deep blue
    const raider = banner("delve:banner_raider", "Raider banner", FROST, [
        "kddddddddddddddk", "kdmmmmmmmmmmmmdk", "kdmmmmmmmmmmmmdk", "kdmmwmmmmmwmmmdk",
        "kdmmwmmwmmwmmmdk", "kdmmwmmwmmwmmmdk", "kdmmwwmwmwwmmmdk", "kdmmmwwwwwmmmmdk",
        "kdmmmmwwwmmmmmdk", "kdmmmmmwmmmmmmdk", "kdmmmmmmmmmmmmdk", "kdmmmmmmmmmmmmdk",
        "kddmmmmmmmmmmddk", "..kddmmmmmmddk..", "....kddmmddk....", "......kddk......",
    ])
    // the town's: a gold sun on red, once a camp is claimed
    const town = banner("delve:banner_town", "Town banner", TOWN, [
        "kddddddddddddddk", "kdrrrrrrrrrrrrdk", "kdrrrrrlrrrrrrdk", "kdrrlrrlrrlrrrdk",
        "kdrrrlmmmlrrrrdk", "kdrrrmlllmrrrrdk", "kdrllmlllmllrrdk", "kdrrrmlllmrrrrdk",
        "kdrrrlmmmlrrrrdk", "kdrrlrrlrrlrrrdk", "kdrrrrrlrrrrrrdk", "kdrrrrrrrrrrrrdk",
        "kddrrrrrrrrrrddk", "..kddrrrrrrddk..", "....kddrrddk....", "......kddk......",
    ])
    const chestSide = art.texture({ palette: CHEST, rows: [
        "kkkkkkkkkkkkkkkk", "kmmmmmmmmmmmmmmk", "kmllllllllllllmk", "kmmmmmmmmmmmmmmk",
        "kiiiiiiiiiiiiiik", "kmmmmmmggmmmmmmk", "kddddddggddddddk", "kmmmmmmmmmmmmmmk",
        "kmllllllllllllmk", "kmmmmmmmmmmmmmmk", "kmllllllllllllmk", "kmmmmmmmmmmmmmmk",
        "kiiiiiiiiiiiiiik", "kmmmmmmmmmmmmmmk", "kddddddddddddddk", "kkkkkkkkkkkkkkkk",
    ] })
    const chestTop = art.texture({ palette: CHEST, rows: Array.from({ length: 16 }, (_, y) =>
        y === 0 || y === 15 ? "kkkkkkkkkkkkkkkk" : y % 5 === 0 ? "kiiiiiiiiiiiiiik" : y % 2 ? "kmllllllllllllmk" : "kmmmmmmmmmmmmmmk") })
    const chest = content.blocks.create("delve:chest", {
        description: "Camp chest",
        matter: "wood", share: 0.6,
        texture: { top: chestTop, bottom: chestTop, sides: chestSide },
        box: [1, 0, 2, 15, 12, 14],
    })

    const smoke = content.effects.create("delve:camp_smoke", {
        life: 4,
        loop: true,
        emitters: [{
            shape: "disc", radius: 0.3, rate: 60,
            speed: [0.6, 1.2], along: 1, life: [5, 8], size: [0.25, 0.5],
            grow: [[0, 0.6], [0.3, 1.4], [1, 2.6]],
            colour: [[0, "#5a5450"], [0.5, "#7a7470"], [1, "#9a9692"]], emission: [[0, 0], [1, 0]], blend: "solid",
            forces: { gravity: -1.6, drag: 0.6, churn: 1.2, churnSize: 2 },
        }],
    })
    const loot = content.effects.create("delve:loot_burst", {
        life: 0.6,
        light: { colour: "#ffd26b", radius: 7, intensity: [[0, 3], [1, 0]], fade: 0.6 },
        emitters: [{
            shape: "sphere", radius: 0.3, burst: 260,
            speed: [3, 6], along: 0.6, life: [0.6, 1.2], size: [0.05, 0.1],
            colour: [[0, "#fff4c0"], [0.5, "#f0c040"], [1, "#9a6e16"]], emission: [[0, 2], [1, 0.4]], blend: "glow",
            forces: { gravity: 9, drag: 1 }, collide: "settle",
        }],
    })
    return { hide: hide.name, raider: raider.name, town: town.name, chest: chest.name, smoke: smoke.name, loot: loot.name }
}

export type LookT = ReturnType<typeof Look>
