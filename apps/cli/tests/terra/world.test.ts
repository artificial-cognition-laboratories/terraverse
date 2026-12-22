// A server's world: its system made a disc or a cube (sprint 188), byte for byte what the create
// menu writes (interface worldgen/config.ts) and the engine reads (terragen tests/code.cpp PlaneWorld).
import { describe, expect, test } from "bun:test"
import { worldCode, WorldInvalid } from "../../src/terra/project/server/world"

const degrees = (radians: number) => radians * 180 / Math.PI

describe("worldCode", () => {
    test("a planet's code is left as it is", () => {
        expect(worldCode("TF30.ZmxhdA", undefined)).toBe("TF30.ZmxhdA")
    })
    test("a disc of the planet's land, as the menu writes it", () => {
        expect(worldCode("TF30.ZmxhdA", { shape: "disc", size: 512, land: "terrain", relief: "planet", at: [degrees(0.6), degrees(0.3)] }))
            .toBe("TF30.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQECALDkjDk")
    })
    test("a cube of noise, the system's own params kept", () => {
        expect(worldCode("TF30.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQ", { shape: "cube", size: 128, land: "noise", relief: "planet", at: [0, 0] }))
            .toBe("TF30.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQIAAYAAgAA")
    })
    test("a flat disc: the relief's byte between the params and the plane's, as the menu writes it", () => {
        const bytes = (code: string) => Uint8Array.from(atob(code.split(".")[2]!.replace(/-/g, "+").replace(/_/g, "/")), c => c.charCodeAt(0))
        const round = bytes(worldCode("TF30.ZmxhdA", { shape: "disc", size: 512, land: "terrain", relief: "planet", at: [0, 0] }))
        const flat = bytes(worldCode("TF30.ZmxhdA", { shape: "disc", size: 512, land: "terrain", relief: "flat", at: [0, 0] }))
        expect(flat.length).toBe(round.length + 1)
        expect([...flat.slice(0, 19)]).toEqual([...round.slice(0, 19)]) // the params: 7 bytes and 12 fields
        expect(flat[19]).toBe(1)                                         // Relief::Flat
        expect([...flat.slice(20)]).toEqual([...round.slice(19)])        // the plane's 7
    })
    test("a code that's a disc already is refused", () => {
        expect(() => worldCode("TF30.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQECALDkjDk", { shape: "cube", size: 128, land: "noise", relief: "planet", at: [0, 0] }))
            .toThrow(WorldInvalid)
    })
})
