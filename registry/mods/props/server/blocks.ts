// The props' blocks, drawn by hand (art.texture) as the torch is, each with the light it gives. Made once, when the
// mod loads; the assets in main.ts place them.

const IRON = { k: "#1c1d20", d: "#2c2e33", m: "#43464d", l: "#5d616a" } as const
const GLOW = { k: "#1c1d20", d: "#2c2e33", y: "#fff1b8", o: "#ffd26b", r: "#f2a23a" } as const
const RUST = { k: "#2a1a12", d: "#4e2c1a", m: "#7a4424", l: "#9c5a30", g: "#5a5e62" } as const
const FIRE = { y: "#ffe27a", o: "#f39a2c", r: "#c4471c" } as const

export function Blocks() {
    const ironFace = art.texture({ palette: IRON, rows: rows(["kdmlmdk.", "kdmlmdk.", "kdmllmk.", "kdmlmdk."]) })
    const lanternSide = art.texture({ palette: GLOW, rows: [
        "................", "................", "....kkkkkkkk....", "....kddddddk....",
        "....kyyoyyyk....", "....kyoooyyk....", "....kyorroyk....", "....kyorroyk....",
        "....kyoooyyk....", "....kyyyyyyk....", "....kkkkkkkk....", "................",
        "................", "................", "................", "................",
    ].reverse() })
    const lanternEnd = art.texture({ palette: GLOW, rows: rows(["....kkkkkkkk....", "....kddddddk...."]) })
    const lampSide = art.texture({ palette: GLOW, rows: [
        ".......kk.......", ".......kk.......", ".......kk.......", ".....kkkkkk.....",
        "....kddddddk....", "....yyyyyyyy....", "................", "................",
        "................", "................", "................", "................",
        "................", "................", "................", "................",
    ] })
    const lampBottom = art.texture({ palette: GLOW, rows: rows(["....yyoooyyy....", "....yoyyyyoy...."]) })
    const barrelSide = art.texture({ palette: RUST, rows: rows([
        "..kdmlmldmlmdk..", "..kdmlmldmlmdk..", "..kgggggggggk...", "..kdmlmldmlmdk..",
    ]) })
    const barrelTop = art.texture({ palette: RUST, rows: rows(["..kddddddddddk..", "..kdkkkkkkkkdk.."]) })
    const fireSide = art.texture({ palette: FIRE, rows: [
        "................", "................", "................", "................",
        "......y.........", ".....yy...y.....", "....yoy..yo.....", "....yoyy.yo.y...",
        "...yoooyyoo.yo..", "...yorooyoryoo..", "..yorrrooorroo..", "..yorrrrorrrro..",
        "..orrrrrrrrrro..", "..orrrrrrrrrro..", "..rrrrrrrrrrrr..", "..rrrrrrrrrrrr..",
    ] })

    const post = content.blocks.create("props:lamp_post", {
        matter: "steel", share: 0.06,
        texture: { top: ironFace, bottom: ironFace, sides: ironFace },
        box: [6, 0, 6, 10, 16, 10],
    })
    const lantern = content.blocks.create("props:lantern", {
        matter: "glass", share: 0.05, light: 14, solid: false,
        texture: { top: lanternEnd, bottom: lanternEnd, sides: lanternSide },
        box: [4, 6, 4, 12, 14, 12],
    })
    const ceilingLamp = content.blocks.create("props:ceiling_lamp", {
        matter: "glass", share: 0.03, light: 13, solid: false,
        texture: { top: lampBottom, bottom: lampBottom, sides: lampSide },
        box: [4, 10, 4, 12, 16, 12],
    })
    const barrel = content.blocks.create("props:barrel", {
        matter: "steel", share: 0.08,
        texture: { top: barrelTop, bottom: barrelTop, sides: barrelSide },
        box: [2, 0, 2, 14, 16, 14],
    })
    const fire = content.blocks.create("props:fire", {
        matter: "wood", share: 0.02, light: 14, solid: false,
        texture: { top: fireSide, bottom: fireSide, sides: fireSide },
        box: [2, 0, 2, 14, 12, 14],
    })
    return { post: post.name, lantern: lantern.name, ceilingLamp: ceilingLamp.name, barrel: barrel.name, fire: fire.name }
}

/** Rows repeated down a face, 16 high: a pattern of a few rows made a whole texture. */
function rows(pattern: readonly string[]): string[] {
    return Array.from({ length: 16 }, (_, i) => pattern[i % pattern.length]!.padEnd(16, ".").slice(0, 16))
}
