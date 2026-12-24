// The camps' layouts (sprint 196), a scene each: a palisade camp, an open one of tents round a fire, and a ruin's
// broken walls. Each marks the same points, so the raid needs no branch on which: its fire, banner, chest, chief and
// guard spots (g0 …).
import type { LookT } from "./look"

/** m across: every layout fits in this square, its middle at the scene's middle. */
export const SIZE = 26
const MID = SIZE / 2
const GUARDS = 8

type Layout = { name: SceneName; ground: BlockName; build(scene: SceneLayout, look: LookT): void }

/** A tent along z: an A of hide five long, its ridge three up, open at the south end. */
function tent(scene: SceneLayout, look: LookT, x: number, z: number): void {
    for (const [y, half] of [[0, 2], [1, 1], [2, 0]] as const)
        for (const side of [-half, half])
            scene.blocks({ from: [x + side, y, z], to: [x + side, y, z + 4], block: look.hide as BlockName })
    scene.blocks({ from: [x - 1, 0, z + 4], to: [x + 1, 1, z + 4], block: look.hide as BlockName })
}

/** The middle of every camp: a fire in a ring of stones, the banner on its pole, the chest, and where its people stand. */
function heart(scene: SceneLayout, look: LookT): void {
    scene.paint({ from: [MID - 2, MID - 2], to: [MID + 2, MID + 2], block: "core:gravel" })
    for (const [dx, dz] of [[-1, -1], [-1, 0], [-1, 1], [0, -1], [0, 1], [1, -1], [1, 0], [1, 1]] as const)
        scene.blocks({ from: [MID + dx, 0, MID + dz], to: [MID + dx, 0, MID + dz], block: "core:stone" })
    scene.blocks({ from: [MID, 0, MID], to: [MID, 0, MID], block: "props:fire" as BlockName })
    scene.mark("fire", { at: [MID, MID], height: 1 })
    // the banner: a pole of spruce, the cloth at its head, seen over the trees
    scene.blocks({ from: [MID + 4, 0, MID - 4], to: [MID + 4, 6, MID - 4], block: "core:spruce_log" })
    scene.blocks({ from: [MID + 4, 7, MID - 4], to: [MID + 4, 8, MID - 4], block: look.raider as BlockName })
    scene.mark("banner", { at: [MID + 4, MID - 4], height: 7 })
    scene.blocks({ from: [MID - 4, 0, MID + 4], to: [MID - 4, 0, MID + 4], block: look.chest as BlockName })
    scene.region("chest", { from: [MID - 6, MID + 2], to: [MID - 2, MID + 6] })
    scene.mark("chief", { at: [MID - 2, MID + 1] })
    for (let i = 0; i < GUARDS; i++) {
        const a = (i / GUARDS) * Math.PI * 2
        scene.mark(`g${i}`, { at: [Math.round(MID + Math.cos(a) * 7), Math.round(MID + Math.sin(a) * 7)] })
    }
    scene.thing("lamp", "props:fire_barrel" as ThingName, { at: [MID + 3, MID + 3] })
}

export const LAYOUTS: readonly Layout[] = [
    {
        // a palisade of spruce, gates north and south
        name: "delve:camp_palisade" as SceneName, ground: "core:dirt",
        build(scene, look) {
            for (const [from, to] of [[[1, 1], [SIZE - 1, 1]], [[1, SIZE - 1], [SIZE - 1, SIZE - 1]], [[1, 1], [1, SIZE - 1]], [[SIZE - 1, 1], [SIZE - 1, SIZE - 1]]] as const)
                scene.blocks({ from: [from[0], 0, from[1]], to: [to[0], 2, to[1]], block: "core:spruce_log" })
            for (const z of [1, SIZE - 1]) scene.blocks({ from: [MID - 1, 0, z], to: [MID + 1, 2, z], block: "air" })
            tent(scene, look, 5, 4); tent(scene, look, SIZE - 6, 4); tent(scene, look, SIZE - 6, SIZE - 9)
            heart(scene, look)
        },
    },
    {
        // tents round the fire, nothing walling them
        name: "delve:camp_open" as SceneName, ground: "core:mud",
        build(scene, look) {
            tent(scene, look, 4, 3); tent(scene, look, MID, 2); tent(scene, look, SIZE - 5, 3)
            tent(scene, look, 4, SIZE - 8); tent(scene, look, SIZE - 5, SIZE - 8)
            heart(scene, look)
        },
    },
    {
        // a ruin's broken walls, the camp made in what's left
        name: "delve:camp_ruin" as SceneName, ground: "core:gravel",
        build(scene, look) {
            const walls: [number, number, number, number, number][] = [
                [2, 2, 12, 2, 3], [16, 2, 23, 2, 2], [2, 2, 2, 10, 3], [2, 16, 2, 23, 1],
                [23, 2, 23, 8, 2], [23, 14, 23, 23, 3], [2, 23, 9, 23, 2], [15, 23, 23, 23, 1],
            ]
            for (const [x0, z0, x1, z1, h] of walls) scene.blocks({ from: [x0, 0, z0], to: [x1, h - 1, z1], block: "core:stone_bricks" })
            tent(scene, look, 6, 6); tent(scene, look, SIZE - 7, SIZE - 10)
            heart(scene, look)
        },
    },
]

export const GUARD_SPOTS = GUARDS

/** Each layout declared as a scene. Load only. */
export function declare(look: LookT): void {
    for (const l of LAYOUTS)
        content.scenes.create(l.name, {
            ground: { block: l.ground, depth: 2, extent: { from: [0, 0], to: [SIZE, SIZE] } },
            clear: { up: 12, margin: 2 },
            layout: scene => l.build(scene, look),
        })
}
