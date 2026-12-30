import { Grid, Placed } from "../../runtime/api/game/scene"
import type { SceneT } from "../../runtime/api/game/scene"
import type { FilmDef, ShotDef, Spot } from "../../runtime/api/film"
import { apart } from "../../runtime/api/film/track"
import type { DryRunT } from "../art/dry"

type Loaded = Awaited<ReturnType<DryRunT["load"]>>

/**
 * What's wrong with a film, as far as can be told without the game: a place that's nowhere in its set, a creature no
 * mod declares, a track no mod has, a camera standing in a wall of its scene. Each names its shot; none, it's sound.
 */
export function check(film: FilmDef, loaded: Loaded): string[] {
    const decl = film.set.scene === null ? null : loaded.scenes.find(s => s.name === film.set.scene)
    if (decl === undefined) return [`set: no mod declares the scene ${film.set.scene}`]
    const scene = decl ? Placed({ world: Grid(), decl: decl, at: [0, 0, 0], lib: loaded.lib }) : null
    const creatures = new Set(loaded.table.creatures.map(c => c.name))
    const problems = Object.entries(film.shots).flatMap(([name, shot]) => [
        ...Object.entries(shot.cast).flatMap(([who, c]) => creatures.has(c.species) ? [] : [`${who}: no mod declares the creature ${c.species}`]),
        ...lost(shot, scene),
        ...(scene ? inWalls(shot, scene) : []),
    ].map(p => `${name}: ${p}`))
    if (film.music !== null && !loaded.table.media.some(m => m.name.startsWith(`${film.music!.replace(":", "--music--")}.`)))
        problems.push(`music: no mod has the track ${film.music} (its assets/music/)`)
    return problems
}

/** Its places that name neither one of its cast nor a point of its scene. */
function lost(shot: ShotDef, scene: SceneT | null): string[] {
    const t = shot.camera
    const named = (spots: readonly Spot[], what: string) => spots.flatMap(s => {
        const { at } = apart(s)
        return typeof at !== "string" || Object.hasOwn(shot.cast, at) || pointOf(scene, at) ? [] : [`${what} ${JSON.stringify(at)}, which is ${scene ? "no point of its scene, nor" : "not"} one of its cast`]
    })
    return [...new Set([
        ...named(t.places, "its camera goes to"), ...named(t.looks, "its camera looks at"),
        ...named(Object.values(shot.cast).map(c => c.at), "it puts a creature at"), ...named(shot.over.flatMap(o => o.pin === null ? [] : [o.pin]), "it pins a piece to"),
    ])]
}

/** Where its camera would be in one of the scene's blocks: at its places, those that don't move. */
function inWalls(shot: ShotDef, scene: SceneT): string[] {
    if (shot.camera.ground) return []
    const grid = scene.model()
    return shot.camera.places.flatMap(s => {
        const { at, off } = apart(s)
        const from = typeof at === "string" ? pointOf(scene, at) : at
        if (!from || (typeof at === "string" && Object.hasOwn(shot.cast, at))) return []
        const cell = [Math.round(from[0] + off[0]), Math.round(from[1] + off[1]), Math.round(from[2] + off[2])] as const
        return grid.solid(...cell) ? [`its camera is inside ${grid.get(cell)} at [${cell.join(", ")}]`] : []
    })
}

function pointOf(scene: SceneT | null, name: string) {
    try {
        return scene?.point(name) ?? null
    } catch {
        return null // (a scene's way of saying it has none: said by whoever asked)
    }
}
