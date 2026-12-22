// Names: everything in a scene a game finds by name, each name the scene's once (points, patches, openings, things),
// and the places its check must be able to walk to (every storey, every region).
import { err } from "../../../../errors"
import type { Area, Vec3 } from "./types"
import type { Placed } from "./thing"
import type { Opening } from "./wall"

export function Names() {
    const taken = new Set<string>()
    const openings = new Map<string, Opening>()
    const points = new Map<string, Vec3>()
    const areas = new Map<string, Area>()
    const things = new Map<string, Placed>()
    const places: { name: string; area: Area }[] = []

    function claim(name: string): void {
        if (taken.has(name)) throw err("SCENE_INVALID", { detail: `the scene names "${name}" twice` })
        taken.add(name)
    }

    return {
        claim: claim,
        point(name: string, at: Vec3): void { claim(name); points.set(name, at) },
        area(name: string, area: Area): void { claim(name); areas.set(name, area) },
        opening(o: Opening): void { claim(o.name); openings.set(o.name, o) },
        thing(t: Placed): void { claim(t.name); things.set(t.name, t) },
        /** A place the check must reach on foot: `area` holds where a player's feet would be. */
        place(name: string, area: Area): void { places.push({ name: name, area: area }) },
        get points(): ReadonlyMap<string, Vec3> { return points },
        get areas(): ReadonlyMap<string, Area> { return areas },
        get openings(): readonly Opening[] { return [...openings.values()] },
        get places(): readonly { name: string; area: Area }[] { return places },
        get things(): readonly Placed[] { return [...things.values()] },
        find: {
            point: (name: string): Vec3 => found("point", points, name),
            area: (name: string): Area => found("area", areas, name),
            opening: (name: string): Opening => found("opening", openings, name),
            thing: (name: string): Placed => found("thing", things, name),
        },
    }
}

export type NamesT = ReturnType<typeof Names>

function found<T>(kind: string, map: ReadonlyMap<string, T>, name: string): T {
    const it = map.get(name)
    if (it === undefined) throw err("SCENE_INVALID", { detail: `the scene has no ${kind} "${name}"` })
    return it
}
