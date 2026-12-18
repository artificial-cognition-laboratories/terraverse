// A server's world: its system made a disc or a cube (sprint 188), byte for byte what the create
// menu writes (interface worldgen/config.ts) and the engine reads (terragen tests/code.cpp PlaneWorld).
import { describe, expect, test } from "bun:test"
import { worldCode, WorldInvalid } from "../../src/terra/project/server/world"

const degrees = (radians: number) => radians * 180 / Math.PI

describe("worldCode", () => {
    test("a planet's code is left as it is", () => {
        expect(worldCode("TF28.ZmxhdA", undefined)).toBe("TF28.ZmxhdA")
    })
    test("a disc of the planet's land, as the menu writes it", () => {
        expect(worldCode("TF28.ZmxhdA", { shape: "disc", size: 512, land: "terrain", at: [degrees(0.6), degrees(0.3)] }))
            .toBe("TF28.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQECALDkjDk")
    })
    test("a cube of noise, the system's own params kept", () => {
        expect(worldCode("TF28.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQ", { shape: "cube", size: 128, land: "noise", at: [0, 0] }))
            .toBe("TF28.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQIAAYAAgAA")
    })
    test("a code that's a disc already is refused", () => {
        expect(() => worldCode("TF28.ZmxhdA.AAKAqoCAAGZAgICAgICAgICCVQECALDkjDk", { shape: "cube", size: 128, land: "noise", at: [0, 0] }))
            .toThrow(WorldInvalid)
    })
})
