/**
 * A server's world code (sprint 188: .agents/planning/sprint-188-world-shapes.md): its `system`,
 * made a disc or a cube by its `world`. The plane's seven bytes go after everything else in the
 * code's params, as the engine reads them (terragen spec/code.cpp readPlane) and the create
 * menu writes them (interface worldgen/config.ts planeBytes).
 */
import type { PlaneWorld } from "../types"

/** Blocks across a plane may be (terragen spec/code.h PLANE_SIZES: the code keeps the index). */
export const PLANE_SIZES = [128, 256, 512, 1024, 2048, 4096, 8192, 16384] as const
/** What a world leaves out: the planet's land, cut from mid-latitudes (where most planets have some). */
export const PLANE_DEFAULTS = { land: "terrain", relief: "planet", at: [34, 17] } as const
const SHAPES = ["disc", "cube"] as const
const LANDS = ["terrain", "noise"] as const
/** How the land stands (terragen spec/code.h Relief, by index): a flat one is a byte before the plane's, a planet's none. */
const RELIEFS = ["planet", "flat"] as const
/** What a code's params are at their defaults (encodeWorldCode of DEFAULTS): a code at defaults leaves them out. */
const DEFAULT_PARAMS = "AAKAqoCAAGZAgICAgICAgICCVQ"
const FIELDS = 12 // the land, tilt and year: what a code's params hold after its 7 bytes of size, star and system

/** Each fault, said as the config would say it; the caller names the file. */
export class WorldInvalid extends Error {}

export function worldCode(system: string, world: PlaneWorld | undefined): string {
    if (!world) return system
    const [version, seed, params, ...bodies] = system.split(".")
    if (!version || !seed) throw new WorldInvalid(`system is a world code ("TF30.…"), not ${JSON.stringify(system)}`)
    const bytes = decode(params ?? DEFAULT_PARAMS)
    if (bytes.length >= FIELDS + 7 + 7) throw new WorldInvalid("system is already a disc's or a cube's code: give a planet's, and the shape in world")
    const relief = world.relief === "planet" ? [] : [RELIEFS.indexOf(world.relief)]
    const plane = [SHAPES.indexOf(world.shape) + 1, PLANE_SIZES.findIndex(s => s === world.size), LANDS.indexOf(world.land), ...place(world.at)]
    return [version, seed, encode(new Uint8Array([...bytes, ...relief, ...plane])), ...bodies].join(".")
}

/** The latitude and longitude (degrees) as the code keeps them: two bytes each, high first. */
function place([lat, lon]: readonly [number, number]): number[] {
    const a = Math.round(((lat * Math.PI / 180 + Math.PI / 2) / Math.PI) * 65535)
    const o = Math.round(((lon * Math.PI / 180 + Math.PI) / (2 * Math.PI)) * 65536) & 0xffff
    return [a >> 8, a & 255, o >> 8, o & 255]
}

const encode = (bytes: Uint8Array) => btoa(String.fromCharCode(...bytes)).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "")
const decode = (text: string) => Uint8Array.from(atob(text.replace(/-/g, "+").replace(/_/g, "/")), c => c.charCodeAt(0))
