import { err } from "../../../errors"
import type { ChannelT } from "../../channel"
import { Call } from "../../wire"

/** A substance, as the matter's table has it. */
export type Substance = {
    readonly id: string
    readonly name: string
    readonly formula: string
    /** g/mol */
    readonly molarMass: number
    /** K at 1 atm; null where it doesn't boil there. */
    readonly boil: number | null
    /** kg/m³, as a solid */
    readonly density: number
    /** J/(kg·K) */
    readonly heatCapacity: number
}

/** Substances — the matter's table, read-only (`content.substances`): asked of the engine once, once the universe runs. */
export function Substances(opts: { channel: ChannelT }) {
    let table: readonly Substance[] | null = null

    function substances(): readonly Substance[] {
        if (table) return table
        const json = opts.channel.ask(Call["content.substances"])
        if (typeof json !== "string") throw err("PROTOCOL", { detail: "content.substances didn't answer" })
        const parsed: unknown = JSON.parse(json)
        if (!Array.isArray(parsed)) throw err("PROTOCOL", { detail: "content.substances isn't a list" })
        table = Object.freeze(parsed.map(s => Object.freeze(s)))
        return table
    }

    /** One by id. Throws SUBSTANCE_UNKNOWN. */
    function substance(id: unknown): Substance {
        const found = substances().find(s => s.id === id)
        if (!found) throw err("SUBSTANCE_UNKNOWN", { detail: `there's no substance ${JSON.stringify(id)}` })
        return found
    }

    return { list: substances, get: substance }
}

export type SubstancesT = ReturnType<typeof Substances>
