import { describe, expect, test } from "bun:test"
import { lib } from "./scene/lib"
import { Panels } from "../../src/runtime/api/game/panels"
import { Wants } from "../../src/runtime/api/wants"
import { Channel } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { Call, MemoryWire } from "../../src/runtime/wire"
import { Handlers } from "../../src/runtime/api/handlers"
import { Stage } from "../../src/runtime/api/film"
import { Worlds } from "../../src/runtime/api/game/worlds"
import { Players, type Player } from "../../src/runtime/api/game/players"
import { Materials } from "../../src/runtime/api/art/material"
import { Shapes } from "../../src/runtime/api/shape"

const shapes = Shapes({ materials: Materials({}) })

/** Scenes and things aren't this test's: one asked for is its mistake. */
const unplaced = (name: string): never => {
    throw new Error(`no scene or thing in this test: ${name}`)
}

// The engine played in memory: one player at `at`, whose time is `reading` there (null: seam); a
// world's spawn and its ground's height (null: none), and what placing answers ("" placed). Each
// place asked for is kept in `placed`.
const noSound = (name: unknown): string => { throw new Error(`no sound ${String(name)}`) }
const noSubstance = (id: unknown): never => { throw new Error(`no substance ${String(id)}`) }

function setup(opts: {
    at: readonly number[] | null
    reading: unknown[] | null
    spawn?: readonly number[] | null
    ground?: number | null
    place?: string
}) {
    const placed: unknown[][] = []
    const memory = MemoryWire({
        answer: (call, args) => {
            if (call === Call["players.list"]) return ["@ana"]
            if (call === Call["player.position"]) return opts.at
            if (call === Call["world.time"]) return opts.reading
            if (call === Call["world.spawn"]) return opts.spawn ?? null
            if (call === Call["world.ground"]) return opts.ground ?? null
            if (call === Call["player.place"]) {
                placed.push([...args])
                return opts.place ?? ""
            }
            return null
        },
    })
    const channel = Channel({ wire: memory.wire })
    const running = Running({ channel: channel })
    const players = Players({ track: noSound, film: () => { throw new Error("no films") }, stage: Stage({ channel: channel, after: () => () => {} }), channel: channel, handlers: Handlers({ running: running }), worlds: Worlds({ channel: channel, running: running, handlers: Handlers({ running: running }), wants: Wants({ channel: channel }), sound: noSound, substance: noSubstance, lib: lib(), scene: unplaced, shape: shapes.of }), wants: Wants({ channel: channel }), running: running, pieces: new Map(), panels: Panels({ channel: channel, running: running, wants: Wants({ channel: channel }), pieces: new Map() }) })
    /** fn, with @ana, inside a window. */
    const within = (fn: (ana: Player) => void) =>
        channel.window(() => {
            players.step({ now: 0, dt: 0, happened: [] })
            fn(players.api.get("@ana")!)
        })
    return { within: within, placed: placed }
}

// a 1200 s day, 14:00, the sun up half of it: dawn at 06:00, dusk at 18:00
const AFTERNOON = ["home", 3, 41, 14, 0.5, "summer", 1200]

describe("Worlds", () => {
    test("a player's world is the one they stand on, held as one handle", async () => {
        const { within } = setup({ at: [10, 64, -3], reading: AFTERNOON })
        await within(ana => {
            expect(ana.position).toEqual([10, 64, -3])
            expect(ana.world.name).toBe("home")
            expect(ana.world).toBe(ana.world)
        })
    })

    test("a calendar reads the time at a place", async () => {
        const { within } = setup({ at: [0, 0, 0], reading: AFTERNOON })
        await within(ana => {
            const now = ana.world.calendar.at(ana.position)
            expect([now.year, now.day, now.hour, now.season, now.dayLength]).toEqual([3, 41, 14, "summer", 1200])
        })
    })

    test("until counts forward to the next moment, in game seconds", async () => {
        const { within } = setup({ at: [0, 0, 0], reading: AFTERNOON })
        await within(ana => {
            const now = ana.world.calendar.at(ana.position)
            expect(now.until("dusk")).toBe(200)        // 4 h of a 24 h day of 1200 s
            expect(now.until("dawn")).toBe(800)        // 16 h on, round midnight
            expect(now.until(14)).toBe(1200)           // now is a whole day away
            expect(() => now.until(24)).toThrow(expect.objectContaining({ code: "ARGUMENT_INVALID" }))
        })
    })

    test("where the sun never sets, dawn and dusk never come", async () => {
        const { within } = setup({ at: [0, 0, 0], reading: ["home", 1, 170, 3, 1, "summer", 1200] })
        await within(ana => {
            const now = ana.world.calendar.at(ana.position)
            expect(now.until("dawn")).toBeNull()
            expect(now.until("noon")).toBe(450)
        })
    })

    test("where the sun never moves, nothing comes", async () => {
        const { within } = setup({ at: [0, 0, 0], reading: ["moon", 1, 1, 9, 1, "spring", 0] })
        await within(ana => {
            expect(ana.world.calendar.at(ana.position).dayLength).toBeNull()
            expect(ana.world.calendar.at(ana.position).until("noon")).toBeNull()
        })
    })

    test("off every world, or not yet placed, says so", async () => {
        const seam = setup({ at: [0, 0, 0], reading: null })
        await seam.within(ana => { expect(() => ana.world).toThrow(expect.objectContaining({ code: "NOT_PLACED" })) })
        const joining = setup({ at: null, reading: AFTERNOON })
        await joining.within(ana => { expect(() => ana.position).toThrow(expect.objectContaining({ code: "NOT_PLACED" })) })
    })

    test("what isn't wired says so", async () => {
        const { within } = setup({ at: [0, 0, 0], reading: AFTERNOON })
        await within(ana => {
            expect(() => (ana.world as unknown as { planet: unknown }).planet).toThrow(expect.objectContaining({ code: "NOT_WIRED" }))
        })
    })

    test("a world's spawn and its ground, or why not", async () => {
        const { within } = setup({ at: [0, 0, 0], reading: AFTERNOON, spawn: [5, 70, -2], ground: 63 })
        await within(ana => {
            expect(ana.world.spawn).toEqual([5, 70, -2])
            expect(ana.world.ground(10, 20)).toBe(63)
        })
        const nowhere = setup({ at: [0, 0, 0], reading: AFTERNOON })
        await nowhere.within(ana => {
            expect(() => ana.world.spawn).toThrow(expect.objectContaining({ code: "NOT_PLACED" }))
            expect(() => ana.world.ground(10, 20)).toThrow(expect.objectContaining({ code: "WRONG_WORLD" }))
        })
    })

    test("placing someone asks the engine, and its no is a refusal", async () => {
        const { within, placed } = setup({ at: [0, 0, 0], reading: AFTERNOON })
        await within(ana => { ana.place([1, 2, 3], ana.world) })
        expect(placed).toEqual([["@ana", 1, 2, 3]])
        const seated = setup({ at: [0, 0, 0], reading: AFTERNOON, place: "@ana is in a seat: they need to get up first" })
        await seated.within(ana => {
            expect(() => ana.place([1, 2, 3])).toThrow("@ana is in a seat: they need to get up first")
        })
        // a position on another world than the one named
        const moon = setup({ at: [0, 0, 0], reading: ["moon", 1, 1, 9, 1, "spring", 0] })
        await moon.within(ana => {
            const home = { name: "home" } as unknown as typeof ana.world
            expect(() => ana.place([1, 2, 3], home)).toThrow(expect.objectContaining({ code: "WRONG_WORLD" }))
        })
    })
})
