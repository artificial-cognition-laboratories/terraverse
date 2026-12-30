// Scenes: maps described, not placed (sprint 190). A mod declares one by name (content.scenes.create) with a
// `layout` that describes it: buildings of storeys and rooms under roofs, walls alone, painted ground, regions,
// marks, things (content.things) and loose blocks. A world places it (`world.scenes.place(name, at)`): the layout
// run there, checked, and built when asked; everything in it found by name. `terra view` draws and checks each.
import { err } from "../../../../errors"
import { Scene, type SceneDef, type SceneT } from "./scene"
import type { ThingT } from "./thing"
import type { PrefabDecl } from "./prefab"
import type { StyleDef } from "./style"
import type { Node } from "../../shape"
import type { Target, Vec3 } from "./types"

/** A scene as a mod declares it: everything a SceneDef is but where it goes, and its layout. */
/** What scenes are built from, by name: the content mods declared, and the node behind a shape handle. */
export type SceneLib = {
    things: (name: string) => ThingT
    styles: (name: string) => StyleDef
    prefabs: (name: string) => PrefabDecl
    shape: (v: unknown, at: string) => Node
}

export type SceneDecl = Omit<SceneDef, "world" | "origin" | keyof SceneLib> & {
    readonly name: string
    /** Describes what's in it: run each time it's placed, against the scene at its place. */
    layout(scene: SceneT): void
}

/** A declared scene described at a place, ready to be checked, built and searched: what scene.layout made. */
export function Placed(opts: { world: Target; decl: SceneDecl; at: Vec3; lib: SceneLib }): SceneT {
    const { name, layout, ...def } = opts.decl
    const scene = Scene({ ...def, ...opts.lib, world: opts.world, origin: opts.at })
    try {
        layout(scene)
    } catch (error) {
        // what the layout got wrong, said with the scene it was wrong in
        const said = error instanceof Error ? error.message : String(error)
        throw err("SCENE_INVALID", { detail: `${name}: ${said}`, cause: error })
    }
    return scene
}

/** A world's scenes: `world.scenes.place(name, at)`. */
export function WorldScenes(opts: { world: Target; scenes: (name: string) => SceneDecl; lib: SceneLib }) {
    return Object.freeze({
        /** The scene `name` described with its origin (its ground's top, its south-west corner) at `at`. */
        place(name: unknown, at: Vec3) {
            const scene = Placed({ world: opts.world, decl: opts.scenes(String(name)), at: at, lib: opts.lib })
            return Object.freeze({
                name: String(name),
                origin: at,
                get whole() { return scene.whole },
                point: scene.point,
                area: scene.area,
                opening: scene.opening,
                placed: scene.placed,
                get openings() { return scene.openings },
                get things() { return scene.things },
                check: scene.check,
                build: scene.build,
            })
        },
    })
}

export { Grid, type GridT } from "./grid"
export type { SceneT, SceneDef } from "./scene"
export type { PrefabDecl } from "./prefab"
export type { StyleDef } from "./style"
export type { ThingT, Placed as PlacedThing } from "./thing"
export type { Opening } from "./wall"
export type { Vec3, Area, Target } from "./types"
