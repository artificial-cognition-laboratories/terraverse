import { err } from "../../../errors"
import type { ConfigsT } from "../configs"
import type { PlaneWorld, Rules, ServerConfigData } from "../types"
import { PLANE_DEFAULTS, PLANE_SIZES, WorldInvalid, worldCode } from "./world"

/**
 * ServerConfig — server.config.ts, read and checked: how this universe is set up. Read
 * without running any mod, so a setup screen or the registry can show it.
 */
export function ServerConfig(opts: { root: string; configs: ConfigsT }) {
    async function read(name: string): Promise<ServerConfigData> {
        return shape(await opts.configs.evaluate("server", opts.root), name)
    }

    return { read: read }
}

export type ServerConfigT = ReturnType<typeof ServerConfig>

const where = "server.config.ts"
const invalid = (detail: string) => err("CONFIG_INVALID", { detail: `${where}: ${detail}` })
const isRecord = (v: unknown): v is Record<string, unknown> => typeof v === "object" && v !== null && !Array.isArray(v)
const RULES = ["damage", "creative"] as const
/** A server's rules, as config and manifest both hold them: each switch a boolean, the hour 0 to 24. */
export function isRules(v: unknown): v is Rules {
    const ruled = ([k, x]: [string, unknown]) => k === "hour" ? typeof x === "number" && x >= 0 && x < 24 : RULES.some(r => r === k) && typeof x === "boolean"
    return isRecord(v) && Object.entries(v).every(ruled)
}
const JOIN = ["anyone", "friends", "invited"] as const

function shape(config: object, name: string): ServerConfigData {
    const title: unknown = Reflect.get(config, "title") ?? name
    const system: unknown = Reflect.get(config, "system")
    const worlds: unknown = Reflect.get(config, "worlds") ?? {}
    const settings: unknown = Reflect.get(config, "settings") ?? {}
    const access: unknown = Reflect.get(config, "access") ?? {}
    const rules: unknown = Reflect.get(config, "rules") ?? {}
    const world = plane(Reflect.get(config, "world"))
    if (typeof title !== "string") throw invalid("title must be a string")
    // the engine reads the code itself, and refuses one it can't; this only catches a slip
    if (typeof system !== "string" || !/^TF\d+\./.test(system)) throw invalid(`system is a world code ("TF9.…"), not ${JSON.stringify(system)}`)
    if (!isRecord(worlds) || !Object.values(worlds).every(b => typeof b === "string" && b.startsWith("@")))
        throw invalid("worlds is { name: \"@body\" }")
    if (!isRecord(settings) || !Object.values(settings).every(isRecord)) throw invalid("settings is { \"@mod/name\": { setting: value } }")
    if (!isRules(rules))
        throw invalid(`rules is { ${RULES.map(r => `${r}?: boolean`).join(", ")}, hour?: 0 to 24 }`)
    if (!isRecord(access)) throw invalid("access is { join?, roles? }")
    const join: unknown = access.join ?? "friends"
    const roles: unknown = access.roles ?? {}
    if (!JOIN.some(j => j === join)) throw invalid(`access.join is ${JOIN.join(", ")}`)
    if (!isRecord(roles) || !Object.values(roles).every(r => Array.isArray(r) && r.every(a => typeof a === "string")))
        throw invalid("access.roles is { role: [\"@account\"] }")
    return {
        title: title,
        system: system,
        world: world,
        code: codeOf(system, world),
        worlds: Object.fromEntries(Object.entries(worlds).map(([k, v]) => [k, String(v)])),
        settings: Object.fromEntries(Object.entries(settings).map(([k, v]) => [k, isRecord(v) ? { ...v } : {}])),
        rules: rules,
        access: {
            join: JOIN.find(j => j === join) ?? "friends",
            roles: Object.fromEntries(Object.entries(roles).map(([k, v]) => [k, Array.isArray(v) ? v.map(String) : []])),
        },
    }
}

// `world`: a disc or a cube, or left out for the system's planets
function plane(world: unknown): PlaneWorld | null {
    if (world === undefined) return null
    const said = `world is { shape: "disc" | "cube", size: ${PLANE_SIZES.join(" | ")}, land?: "terrain" | "noise", relief?: "planet" | "flat", at?: [latitude, longitude] }`
    if (!isRecord(world)) throw invalid(said)
    const { shape, size, land = PLANE_DEFAULTS.land, relief = PLANE_DEFAULTS.relief, at = PLANE_DEFAULTS.at } = world
    const [lat, lon]: unknown[] = Array.isArray(at) && at.length === 2 ? at : []
    const place = typeof lat === "number" && typeof lon === "number" ? [lat, lon] as const : null
    if ((shape !== "disc" && shape !== "cube") || !PLANE_SIZES.some(s => s === size) || (land !== "terrain" && land !== "noise") || (relief !== "planet" && relief !== "flat") || !place
        || Object.keys(world).some(k => !["shape", "size", "land", "relief", "at"].includes(k)))
        throw invalid(said)
    // (noise makes its own hills, whatever the planet's relief: a flat one there would be ignored)
    if (relief === "flat" && land === "noise") throw invalid("world.relief \"flat\" levels the planet's land: give land \"terrain\" (the default) with it")
    if (Math.abs(place[0]) > 90 || Math.abs(place[1]) > 180) throw invalid("world.at is [latitude −90..90, longitude −180..180]")
    return { shape: shape, size: Number(size), land: land, relief: relief, at: [place[0], place[1]] }
}

function codeOf(system: string, world: PlaneWorld | null): string {
    try {
        return worldCode(system, world ?? undefined)
    } catch (e) {
        if (e instanceof WorldInvalid) throw invalid(e.message)
        throw e
    }
}
