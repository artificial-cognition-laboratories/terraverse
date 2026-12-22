import { err } from "../../../errors"
import type { RunningT } from "../../running"
import type { SceneDecl } from "../game/scene"

const NAME = /^[a-z0-9_]+:[a-z0-9_]+$/

/**
 * Scenes — the maps mods declare while they load (sprint 190): the ground a scene lays, the sky it clears, how its
 * check walks it, and its `layout`, run each time it's placed (`world.scenes.place(name, at)`) to describe what's
 * in it. Known only to the runtime: the engine sees the blocks it lays. `terra view` draws and checks every one.
 */
export function Scenes(opts: { running: RunningT }) {
    const scenes = new Map<string, SceneDecl>()
    let sealed = false

    function create(name: unknown, def: unknown): { readonly name: string } {
        const mod = opts.running.loadingMod()
        if (sealed || !mod) throw err("CONTENT_SEALED", { detail: `${String(name)}: scenes are declared while mods load` })
        if (typeof name !== "string" || !NAME.test(name)) throw err("NAME_INVALID", { detail: `${JSON.stringify(name)} isn't prefix:lower_case` })
        if (!name.startsWith(`${mod.prefix}:`)) throw err("NAME_NOT_YOURS", { detail: `${mod.name} creates ${mod.prefix}:…, not ${name}` })
        if (scenes.has(name)) throw err("NAME_TAKEN", { detail: `${name} was already declared` })
        const d = def as Partial<SceneDecl> | null
        if (!d || typeof d.layout !== "function" || typeof d.ground !== "object" || typeof d.clear !== "object")
            throw err("ARGUMENT_INVALID", { detail: `${name}: a scene is { ground, clear, layout(scene) { … } }` })
        scenes.set(name, Object.freeze({ ...(d as SceneDecl), name: name }))
        return Object.freeze({ name: name })
    }

    return {
        create: create,
        get(name: unknown): SceneDecl {
            const found = typeof name === "string" ? scenes.get(name) : undefined
            if (!found) throw err("SCENE_UNKNOWN", { detail: `there's no scene ${String(name)}` })
            return found
        },
        /** Every scene declared: what terra view draws. */
        list: (): readonly SceneDecl[] => [...scenes.values()],
        seal(): void { sealed = true },
    }
}

export type ScenesT = ReturnType<typeof Scenes>
