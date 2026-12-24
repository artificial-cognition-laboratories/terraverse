import { Materials } from "../../../src/runtime/api/art/material/materials"
import { Shapes } from "../../../src/runtime/api/shape"
import type { SceneLib, ThingT } from "../../../src/runtime/api/game/scene"
import type { PrefabDecl } from "../../../src/runtime/api/game/scene"
import type { StyleDef } from "../../../src/runtime/api/game/scene"

/** What a test's scene is built from: its things, styles and prefabs by name, and the real shapes. */
export function lib(o: { things?: (name: string) => ThingT; styles?: Record<string, StyleDef>; prefabs?: Record<string, PrefabDecl["build"]> } = {}): SceneLib {
    const shapes = Shapes({ materials: Materials({}) })
    return {
        things: o.things ?? (name => { throw new Error(`no thing ${name}`) }),
        styles: name => o.styles?.[name] ?? (() => { throw new Error(`no style ${name}`) })(),
        prefabs: name => {
            const build = o.prefabs?.[name]
            if (!build) throw new Error(`no prefab ${name}`)
            return { name: name, build: build }
        },
        shape: shapes.of,
    }
}
