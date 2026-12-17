// Writes each library's tuning header from its tuning.json (library/platform/tune/tune.h says what they are):
// a struct of the shipped values and the table of knobs a lab reads. It writes the JSON back in one
// form too (its keys in the order below, tabs), since a lab saves it through jsoncpp, which sorts
// them: so a saved change is only the values in the diff. --check fails if either is stale.
//     bun gen:tuning [--check]
import { Glob } from "bun"
import { dirname, relative } from "node:path"

const game = `${import.meta.dir}/../..`
const ONE = 1n << 16n // library/platform/fixed: FRAC

type Kind = "fix" | "int"
type Knob = { name: string, kind: Kind, value: string, min: string, max: string, unit: string, tier: string, why: string }
type Group = { name: string, why: string, knobs: Knob[] }
type Tier = { name: string, why: string }
type Table = { why: string, namespace: string, header: string, tiers: Tier[], groups: Group[] }

// The JSON in its one form: each object's keys in the schema's order
const canonical = (t: Table) => JSON.stringify({
    why: t.why, namespace: t.namespace, header: t.header,
    tiers: t.tiers.map((r) => ({ name: r.name, why: r.why })),
    groups: t.groups.map((g) => ({
        name: g.name, why: g.why,
        knobs: g.knobs.map((k) => ({ name: k.name, kind: k.kind, value: k.value, min: k.min, max: k.max, unit: k.unit, tier: k.tier, why: k.why })),
    })),
}, null, "\t") + "\n"

const Refused = (file: string, why: string) => new Error(`${file}: ${why}`)

// A value as written, as the field holds it: tune::parse's rule (a fixed one truncated, as ratio())
const raw = (text: string, kind: Kind, where: string): bigint => {
    const integer = (s: string) => {
        if (!/^-?\d{1,12}$/.test(s)) throw Refused(where, `"${text}" isn't a number`)
        return BigInt(s)
    }
    const fits = (v: bigint) => {
        if (v < -(2n ** 31n) || v >= 2n ** 31n) throw Refused(where, `"${text}" is out of range`)
        return v
    }
    if (kind === "int") return fits(integer(text))
    if (text.includes("/")) {
        const [a, b] = text.split("/")
        if (integer(b) === 0n) throw Refused(where, `"${text}" divides by nothing`)
        return fits(integer(a) * ONE / integer(b)) // (BigInt division truncates, as C++'s)
    }
    if (text.includes(".")) {
        const [whole, part] = text.split(".")
        if (!/^\d{1,9}$/.test(part)) throw Refused(where, `"${text}" isn't a number`)
        const negative = whole.startsWith("-")
        const w = whole === "" || whole === "-" ? 0n : integer(whole)
        const denominator = 10n ** BigInt(part.length)
        const n = (negative ? -1n : 1n) * ((w < 0n ? -w : w) * denominator + BigInt(part))
        return fits(n * ONE / denominator)
    }
    return fits(integer(text) * ONE)
}

const cString = (s: string) => `"${s.replace(/\\/g, "\\\\").replace(/"/g, "\\\"")}"`
const capital = (s: string) => s.replace(/(^|_)(\w)/g, (_, __, c: string) => c.toUpperCase())
const NAME = /^[a-z][a-z0-9_]*$/

const header = (file: string, table: Table) => {
    const tiers = table.tiers.map((t) => t.name)
    if (tiers.length === 0) throw Refused(file, "no tiers")
    const seen = new Set<string>()
    for (const group of table.groups) {
        if (!NAME.test(group.name)) throw Refused(file, `group "${group.name}" isn't a name`)
        for (const k of group.knobs) {
            const where = `${file}: ${group.name}.${k.name}`
            if (!NAME.test(k.name)) throw Refused(where, "isn't a name")
            if (seen.has(`${group.name}.${k.name}`)) throw Refused(where, "is there twice")
            seen.add(`${group.name}.${k.name}`)
            if (k.kind !== "fix" && k.kind !== "int") throw Refused(where, `kind "${k.kind}" is neither fix nor int`)
            if (!tiers.includes(k.tier)) throw Refused(where, `tier "${k.tier}" isn't one of ${tiers.join(", ")}`)
            const [v, lo, hi] = [raw(k.value, k.kind, where), raw(k.min, k.kind, where), raw(k.max, k.kind, where)]
            if (lo > hi || v < lo || v > hi) throw Refused(where, `${k.value} isn't within ${k.min}..${k.max}`)
            if (!k.unit || !k.why) throw Refused(where, "needs a unit and a why")
        }
    }
    const source = relative(game, file)
    const structs = table.groups.map((g) => {
        const fields = g.knobs.map((k) =>
            `\t${k.kind === "fix" ? "fix" : "int32_t"} ${k.name} = ${raw(k.value, k.kind, file)}; // ${k.value} ${k.unit}`)
        return `// ${g.why}\nstruct ${capital(g.name)}\n{\n${fields.join("\n")}\n};\n`
    })
    const knobs = table.groups.flatMap((g) => g.knobs.map((k) => {
        const field = `t.${g.name}.${k.name}`
        return `\t{ ${cString(`${g.name}.${k.name}`)}, ::tune::Kind::${capital(k.kind)}, Tier::${capital(k.tier)}, ` +
            `${cString(k.value)}, ${cString(k.min)}, ${cString(k.max)}, ${cString(k.unit)},\n\t\t${cString(k.why)},\n` +
            `\t\t[](const Tuning &t) -> const int32_t & { return ${field}; }, [](Tuning &t) -> int32_t & { return ${field}; } },`
    }))
    return `// Generated by apps/game/scripts/gen/tuning.ts from ${source}. Don't edit:
// change the JSON (or tune it in its lab) and run \`bun gen:tuning\` in apps/game.
// ${table.why}
#pragma once

#include "library/platform/tune/tune.h"

namespace ${table.namespace} {

// What a change to a knob makes again
enum class Tier : uint8_t {
${table.tiers.map((t) => `\t${capital(t.name)}, // ${t.why}`).join("\n")}
};
inline constexpr const char *TIER_NAMES[] = { ${tiers.map(cString).join(", ")} };

${structs.join("\n")}
struct Tuning
{
${table.groups.map((g) => `\t${capital(g.name)} ${g.name};`).join("\n")}
};

struct Group { const char *name, *why; };
inline constexpr Group GROUPS[] = {
${table.groups.map((g) => `\t{ ${cString(g.name)}, ${cString(g.why)} },`).join("\n")}
};

using Knob = ::tune::Knob<Tuning, Tier>;
inline constexpr Knob KNOBS[] = {
${knobs.join("\n")}
};

} // namespace ${table.namespace}
`
}

const check = process.argv.includes("--check")
let stale = 0
for await (const found of new Glob("library/**/tuning.json").scan({ cwd: game, absolute: true })) {
    const table = JSON.parse(await Bun.file(found).text()) as Table
    const out = `${dirname(found)}/${table.header}`
    for (const [file, text] of [[out, header(found, table)], [found, canonical(table)]]) {
        if ((await Bun.file(file).text().catch(() => "")) === text) continue
        if (check) {
            console.error(`${relative(game, file)} is stale: run \`bun gen:tuning\` in apps/game`)
            stale++
        } else {
            await Bun.write(file, text)
            console.log(`wrote ${relative(game, file)}`)
        }
    }
}
if (stale) process.exit(1)
