// The boundaries between src/'s three parts, held (.agents/planning/arc-testing.md, phase 1): which part may
// include which, and g_settings kept out of the engine. What crosses today is recorded in src/boundaries.txt and
// may only shrink: a new crossing fails, and so does a line for one that's gone, so the record is always what's
// there. --update writes the record as things are (only ever to take lines out: a new crossing is fixed, not
// recorded, unless it's decided otherwise).
//     bun check:boundaries [--update]
import { Glob } from "bun"

const game = `${import.meta.dir}/../..`
const record = `${game}/src/boundaries.txt`

// What each part may include of src/ and tests/ (libraries and the system's headers are open to all)
export const RULES: Record<string, string[]> = {
    engine: ["src/engine/"],
    server: ["src/engine/", "src/server/"],
    client: ["src/engine/", "src/client/", "src/server/server.h"], // the server's door: it hosts a world played alone
}
const OURS = ["src/", "tests/"]

export type Source = { file: string, text: string } // file: from apps/game, as "src/engine/…"
export type Found = { crossings: string[], settings: number }

const INCLUDE = /^[ \t]*#[ \t]*include[ \t]*"([^"]+)"/gm
const SETTINGS = /\bg_settings\b/g

// Each include of one part reaching what it may not, as "file -> include", and g_settings in the engine
export const find = (sources: Source[]): Found => {
    const crossings: string[] = []
    let settings = 0
    for (const { file, text } of sources) {
        const part = file.split("/")[1]
        const allowed = RULES[part]
        if (!allowed) continue
        for (const [, path] of text.matchAll(INCLUDE))
            if (OURS.some((o) => path.startsWith(o)) && !allowed.some((a) => path.startsWith(a)))
                crossings.push(`${file} -> ${path}`)
        if (part === "engine") settings += text.match(SETTINGS)?.length ?? 0
    }
    return { crossings: crossings.sort(), settings: settings }
}

export const write = (f: Found) => [
    "# What crosses src/'s boundaries today, kept by apps/game/scripts/check/boundaries.ts: it may only shrink.",
    "# A line goes when its include does (bun check:boundaries --update). .agents/planning/arc-testing.md, phase 1.",
    `g_settings in engine: ${f.settings}`,
    ...f.crossings,
].join("\n") + "\n"

export const read = (text: string): Found => {
    const lines = text.split("\n").filter((l) => l && !l.startsWith("#"))
    const head = lines.shift()?.match(/^g_settings in engine: (\d+)$/)
    if (!head) throw new Error(`${record}: its first line isn't "g_settings in engine: <n>"`)
    return { crossings: lines, settings: Number(head[1]) }
}

// What's wrong with now against the record: crossings new, crossings gone, and the count up or down
export const compare = (kept: Found, now: Found) => {
    const was = new Set(kept.crossings), is = new Set(now.crossings)
    return {
        added: now.crossings.filter((c) => !was.has(c)),
        gone: kept.crossings.filter((c) => !is.has(c)),
        settings: now.settings - kept.settings,
    }
}

const sources = async (): Promise<Source[]> => {
    const out: Source[] = []
    for await (const file of new Glob("src/{engine,server,client}/**/*.{h,cpp,mm}").scan(game))
        out.push({ file: file, text: await Bun.file(`${game}/${file}`).text() })
    return out
}

if (import.meta.main) {
    const now = find(await sources())
    if (process.argv.includes("--update")) {
        await Bun.write(record, write(now))
        console.log(`boundaries: recorded ${now.crossings.length} crossings, g_settings in engine ${now.settings}`)
        process.exit(0)
    }
    const d = compare(read(await Bun.file(record).text()), now)
    const said: string[] = []
    if (d.added.length) said.push(`crosses a boundary (${Object.entries(RULES).map(([p, a]) => `${p} may include ${a.join(", ")}`).join("; ")}):`, ...d.added.map((c) => `  ${c}`))
    if (d.settings > 0) said.push(`g_settings in the engine went up by ${d.settings}: give the setting in the system's Opts instead`)
    if (d.gone.length || d.settings < 0) said.push("fixed, so the record shrinks: bun check:boundaries --update", ...d.gone.map((c) => `  gone: ${c}`))
    if (said.length) {
        console.error(`boundaries:\n${said.join("\n")}`)
        process.exit(1)
    }
    console.log(`boundaries: held (${now.crossings.length} crossings and g_settings ${now.settings} left in the engine)`)
}
