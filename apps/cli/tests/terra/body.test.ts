// A mind's body as terra speaks for it (sprint 209): what a fit asked for comes to, the contract's skills and truth
// each way, and a place request's fit.
import { describe, expect, test } from "bun:test"
import { contract, fit, FitRefused, wire } from "../../src/terra/body"
import { SENSES } from "../../src/terra/body/fit"
import { requests } from "../../src/terra/world/requests"

const engine = (asked: unknown) => JSON.parse(fit.engine(fit.read(asked)))
const why = (asked: unknown): string => {
    try {
        fit.read(asked)
    } catch (cause) {
        if (cause instanceof FitRefused) return cause.message
        throw cause
    }
    return ""
}

describe("fit", () => {
    test("none asked is a whole body, as it was before there were fits", () => {
        expect(fit.read(null)).toEqual(fit.read("full"))
        const full = engine(null)
        expect(full.eye).toEqual({ width: 320, height: 240, rate: 30 })
        expect(Object.keys(full.senses).length).toBe(SENSES.length)
        expect(full.skills).toBeUndefined() // every one
        expect(full.knows).toBe("loaded")
    })
    test("raw has no place, no names and no skills", () => {
        const raw = engine("raw")
        expect(raw.senses.position).toBeUndefined()
        expect(raw.senses.blocks).toBeUndefined()
        expect(raw.skills).toEqual([])
        expect(raw.knows).toBe("seen")
        expect(raw.reflexes).toEqual([])
        expect(raw.memory).toBe(false)
    })
    test("a mind's helps are its fit's to say: which reflexes it may turn on, and whether its body remembers", () => {
        const given = engine({ base: "symbolic", acts: { reflexes: ["air"], memory: false } })
        expect(given.reflexes).toEqual(["air"])
        expect(given.memory).toBe(false)
        expect(engine("symbolic").reflexes).toBeUndefined() // every one, each off till it's turned on
        expect(why({ acts: { reflexes: "air" } })).toContain("acts.reflexes")
    })
    test("symbolic has no eye and no muscles", () => {
        const symbolic = engine("symbolic")
        expect(symbolic.eye).toBeNull()
        expect(symbolic.muscles).toBe(false)
    })
    test("an object is over its base, sense by sense", () => {
        const given = engine({ base: "guided", senses: { eye: { size: [640, 480], rate: 10 }, imu: { noise: 0.02 }, joints: false, position: true }, acts: { skills: ["goTo", "stop"] }, record: ["truth"] })
        expect(given.eye).toEqual({ width: 640, height: 480, rate: 10 })
        expect(given.senses.imu).toEqual({ noise: 0.02 })
        expect(given.senses.joints).toBeUndefined()
        expect(given.senses.position).toEqual({})
        expect(given.senses.contact).toEqual({})
        expect(given.skills).toEqual(["goTo", "stop"])
        expect(given.truth).toBe(true)
    })
    test("a preset isn't changed by what's asked over it", () => {
        fit.read({ base: "raw", senses: { imu: false } })
        expect(engine("raw").senses.imu).toEqual({})
    })
    test("what can't be given is refused, by name", () => {
        expect(why("robot")).toContain("depth")
        expect(why("rwa")).toContain("raw, guided, symbolic, full")
        expect(why({ senses: { depth: true } })).toContain("depth")
        expect(why({ sences: {} })).toContain("sences")
        expect(why({ senses: { chat: { noise: 1 } } })).toContain("noise")
        expect(why({ senses: { hurt: { rate: 2 } } })).toContain("rate")
        expect(why({ senses: { eye: { size: [320] } } })).toContain("width")
        expect(why({ knows: "all" })).toContain("seen")
        expect(why({ base: "symbolic", senses: { interoception: false, position: false }, record: ["truth"] })).toContain("truth")
    })
})

describe("the contract", () => {
    const hello = wire.read(JSON.stringify({ t: "hello", name: "a", step: 16, frames: [], senses: [], controls: [], skills: [{ name: "goTo" }], truth: [{ name: "x", unit: "m" }] }))
    if (hello.t !== "hello") throw new Error("a hello that isn't")

    test("a manifest has the body's skills", () => {
        expect(contract.manifest(hello).skills).toEqual([{ name: "goTo" }])
    })
    test("a skill asked for and let go reaches the body by its id", () => {
        expect(contract.heard('{"type":"skill","id":"7","name":"goTo","args":{"at":[1,2]}}')).toEqual({ body: { t: "skill", id: "7", name: "goTo", args: { at: [1, 2] } } })
        expect(contract.heard('{"type":"cancel","id":"7"}')).toEqual({ body: { t: "cancel", id: "7" } })
        expect(contract.heard('{"type":"skill","name":"goTo"}')).toHaveProperty("refused")
        expect(contract.heard('{"type":"cancel"}')).toHaveProperty("refused")
    })
    test("how it's going and how it ended come back as skill updates", () => {
        const going = wire.read('{"t":"skill","id":"7","state":"running","progress":{"left":4}}')
        expect(going.t === "skill" && contract.skill(going)).toEqual({ type: "skill", id: "7", state: "running", progress: { left: 4 } })
        const failed = wire.read('{"t":"skill","id":"7","state":"failed","result":{"outcome":"no_way"},"error":"no way"}')
        expect(failed.t === "skill" && contract.skill(failed)).toEqual({ type: "skill", id: "7", state: "failed", result: { outcome: "no_way" }, error: "no way" })
        expect(() => wire.read('{"t":"skill","id":"7","state":"lost"}')).toThrow("lost")
    })
    test("truth is a message of its own, with its components", () => {
        const so = wire.read('{"t":"truth","at":40,"v":[1.5]}')
        expect(so.t === "truth" && contract.truth(so, hello.truth)).toEqual({ type: "truth", sensed: 40, values: [1.5], components: [{ name: "x", unit: "m" }] })
    })
})

describe("place", () => {
    test("carries the fit as it was asked for", () => {
        expect(requests.read('{"type":"place","id":1,"body":"player","name":"a","fit":"raw"}')).toEqual({ type: "place", id: 1, body: "player", name: "a", token: null, fit: "raw" })
        expect(requests.read('{"type":"place","id":1,"body":"player","name":"a"}')).toHaveProperty("fit", null)
    })
})
