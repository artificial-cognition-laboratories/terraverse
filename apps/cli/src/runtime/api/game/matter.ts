import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import { Call } from "../../wire"
import { checks } from "../checks"
import type { Substance } from "../content/substances"

type Vec3 = readonly [number, number, number]

/** The weather at a place, now. */
export type WeatherReading = {
    /** K */
    readonly temperature: number
    /** 0–1 */
    readonly humidity: number
    /** mm/h */
    readonly precipitation: number
    readonly snow: boolean
    /** m/s, east and north */
    readonly wind: readonly [number, number]
    /** Pa */
    readonly pressure: number
}

const IGNITES = 1100 // K: what ignite brings a block to; whether it burns is its matter's

/**
 * Matter — the world's matter, weather and sound as mods reach them: heat into a block, a substance
 * added, temperatures read, the weather at a place, and a mod's sounds played. The engine simulates
 * what follows: you never spread fire, you light it.
 */
export function Matter(opts: { channel: ChannelT; sound: (name: unknown) => string; substance: (id: unknown) => Substance }) {
    function of(world: string) {
        const at = (pos: unknown) => checks.vec3(pos)
        const matter = Object.freeze({
            temperature(pos: Vec3): number {
                const k = opts.channel.ask(Call["matter.temperature"], world, ...at(pos))
                if (typeof k !== "number") throw err("PROTOCOL", { detail: "matter.temperature didn't answer" })
                return k
            },
            /** Heat in (positive) or out (negative), J. */
            heat(pos: Vec3, joules: number) {
                opts.channel.ask(Call["matter.warm"], world, ...at(pos), number(joules, "joules"))
            },
            /** A temperature outright, whatever it takes. Doesn't conserve. */
            setTemperature(pos: Vec3, kelvin: number) {
                opts.channel.ask(Call["matter.heat"], world, ...at(pos), number(kelvin, "kelvin"))
            },
            /** Lit, if there's anything to burn and air to burn it in. */
            ignite(pos: Vec3) {
                opts.channel.ask(Call["matter.heat"], world, ...at(pos), IGNITES)
            },
            /** Matter added to a block's open space, kg, at a temperature (default 293 K). Doesn't conserve. */
            put(pos: Vec3, id: string, kg: number, e?: { kelvin?: number }) {
                const s = opts.substance(id)
                const mol = (number(kg, "kg") * 1000) / s.molarMass
                opts.channel.ask(Call["matter.add"], world, ...at(pos), s.id, mol, number(e?.kelvin ?? 293, "kelvin"))
            },
            pressure: () => checks.unwired("world.matter.pressure"),
            contents: () => checks.unwired("world.matter.contents"),
            take: () => checks.unwired("world.matter.take"),
            release: () => checks.unwired("world.matter.release"),
            on: () => checks.unwired("world.matter.on"),
        })
        const weather = Object.freeze({
            /** Now, here; null where the world has no weather (a flat world, a seam). */
            at(pos: Vec3): WeatherReading | null {
                const r = opts.channel.ask(Call["climate.at"], world, ...at(pos))
                if (r === null || r === undefined) return null
                if (!Array.isArray(r) || r.length !== 7) throw err("PROTOCOL", { detail: "climate.at didn't answer a reading" })
                const [temperature, humidity, precipitation, snow, east, north, pressure] = r
                return Object.freeze({
                    temperature: Number(temperature), humidity: Number(humidity), precipitation: Number(precipitation),
                    snow: snow === true, wind: Object.freeze([Number(east), Number(north)] as const), pressure: Number(pressure),
                })
            },
        })
        /** One of a mod's sounds ("hello:door": its assets/sounds/door.ogg), heard from a place. */
        function sound(name: string, pos: Vec3, e?: { gain?: number; distance?: number }) {
            const media = opts.sound(name)
            opts.channel.tell(Call["sound.play"], media, world, ...at(pos), number(e?.gain ?? 1, "gain"), number(e?.distance ?? 32, "distance"))
        }
        return { matter: matter, weather: weather, sound: sound }
    }

    return { of: of }
}

function number(n: unknown, what: string): number {
    if (typeof n !== "number" || !Number.isFinite(n)) throw err("ARGUMENT_INVALID", { detail: `${what} is a number` })
    return n
}

export type MatterT = ReturnType<typeof Matter>
