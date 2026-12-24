// The arena (sprint 190): the map a match is played on, whichever it is, as the one handle the rules use. A map is a
// scene the horde mod declares (yard/, town/: content.scenes), placed in the world by name, and what the rules need
// named in it: the door that's bought open, the wall the gun's sold from, what windows are boarded with. Each window
// says the room it lets the horde into by a tag ("room:yard"); one without isn't theirs. Built new at the start of
// every match, so it's whole again whatever the last one broke. The maps in MAPS; the one played in RULES.map.
import "../cottage"
import "../farm"
import "../town"
import "../yard"

/** The rooms the horde comes into: the first open from the start, the second once its door's bought. */
export type Room = "yard" | "store"
export type Window = {
    room: Room
    /** Its boards, low first. */
    boards: readonly Vec3[]
    /** Where a zombie comes from, outside it. */
    outside: Vec3
}

/**
 * Each map: its scene, where its start is from its origin (the arena is placed with its start at the spawn), and its
 * names. A map of one zone has no door to buy (null).
 */
export const MAPS = {
    farm: { scene: "horde:farm", start: [30, 26], door: null, gun: "gun", boards: "materials:timber" },
    yard: { scene: "horde:yard", start: [6, 8], door: "door", gun: "gun", boards: "materials:timber" },
    town: { scene: "horde:town", start: [48, 48], door: "vault door", gun: "gun", boards: "materials:timber" },
} as const satisfies Record<string, { scene: SceneName; start: Flat; door: string | null; gun: string; boards: BlockName }>
export type MapName = keyof typeof MAPS

const ROOMS: readonly Room[] = ["yard", "store"]
/** The room a window's tag names, or null: not one the horde comes by. */
function roomOf(tags: readonly string[]): Room | null {
    const tag = tags.find(t => t.startsWith("room:"))
    if (!tag) return null
    const room = ROOMS.find(r => r === tag.slice(5))
    if (!room) throw new Error(`a window's tag ${tag} names no room the horde knows (${ROOMS.join(", ")})`)
    return room
}

export function Arena(opts: { world: World; map: MapName; /** Where its start goes. */ at: Vec3 }) {
    const map = MAPS[opts.map]
    const origin: Vec3 = [opts.at[0] - map.start[0], opts.at[1], opts.at[2] - map.start[1]]
    const scene = opts.world.scenes.place(map.scene, origin)

    const windows: Window[] = scene.openings.filter(o => o.kind === "window").flatMap(o => {
        const room = roomOf(o.tags)
        return room ? [{ room: room, boards: o.cells, outside: o.outside }] : []
    })
    const door = map.door === null ? null : scene.opening(map.door)

    return {
        world: opts.world,
        whole: scene.whole,
        windows: windows,
        /** The door that's bought open; none on a map of one zone. */
        door: door?.area ?? null,
        /** Where players stand at the start. */
        start: scene.point("start"),
        /** Where the gun's sold. */
        gun: scene.area(map.gun),
        /** The land made, levelled and the map built on it, as new. */
        build: () => scene.build(),
        openDoor: () => door?.open(),
        /** A window's board back, the lowest missing first; false when it's whole. */
        board: (win: Window): boolean => {
            const gone = win.boards.find(b => opts.world.get(b) === "air")
            if (!gone) return false
            opts.world.set(gone, map.boards)
            return true
        },
        boarded: (win: Window): number => win.boards.filter(b => opts.world.get(b) === map.boards).length,
    }
}

export type ArenaT = ReturnType<typeof Arena>
