import { existsSync, readFileSync, rmSync } from "node:fs"
import { tmpdir } from "node:os"
import { randomUUID } from "node:crypto"

/** How a process ended, as Bun reports it. */
export type Exit = {
    code: number
    /** The signal that ended it ("SIGKILL", or its number where Bun has no name), or null when it exited. */
    signal: string | number | null
}

/**
 * Blackbox — the engine's last second, for a parent that started it (the engine's
 * blackbox.h): a file it names and hands the engine (TERRAVERSE_BLACKBOX), which the engine
 * rewrites once a second. When the engine ends unasked, `verdict` says how it died and
 * what it was doing, including a SIGKILL that left the engine no chance to say anything.
 * The file is deleted either way.
 */
export function Blackbox(opts: { dir?: string } = {}) {
    const path = `${opts.dir ?? tmpdir()}/terraverse-blackbox-${randomUUID()}.txt`

    /** How it ended, and its box, as lines for a person; null for a clean exit. */
    function verdict(exit: Exit): string | null {
        const box = existsSync(path) ? readFileSync(path, "utf8") : null
        clear()
        if (exit.signal === null && exit.code === 0) return null
        const how = exit.signal !== null ? `killed by ${typeof exit.signal === "number" ? `signal ${exit.signal}` : exit.signal}` : `exit code ${exit.code}`
        const lines = [`the engine ended: ${how}`]
        const why = cause(exit, box)
        if (why) lines.push(why)
        if (box) lines.push("its black box, at most a second before:", ...box.trimEnd().split("\n").map(l => `  ${l}`))
        else lines.push("it left no black box (it died before writing one)")
        return lines.join("\n")
    }

    function clear() {
        rmSync(path, { force: true })
        rmSync(`${path}.next`, { force: true })
    }

    return {
        /** What the engine's environment gains. Versions from before the box ignore it. */
        env: { TERRAVERSE_BLACKBOX: path },
        verdict: verdict,
        clear: clear,
    }
}

export type BlackboxT = ReturnType<typeof Blackbox>

/** Why a death happened, where the box and the system can tell. */
function cause(exit: Exit, box: string | null): string | null {
    if (box) {
        const group = field(box, "cgroup")
        const before = Number(field(box, "oom kills"))
        const now = group ? oomKills(group) : null
        if (now !== null && now > before)
            return `the kernel's out-of-memory killer took ${now - before} process(es) in its cgroup since the box was written: it ran out of memory`
    }
    const limit = box ? field(box, "realtime limit") : null
    if (exit.signal === "SIGKILL" && limit !== null)
        return `SIGKILL, with a realtime limit of ${limit} µs on the process: likely the kernel's, which logs nothing (the engine's realtime.h); else systemd-oomd, a parent, or a kill -9`
    if (exit.signal === "SIGKILL")
        return "SIGKILL, and no out-of-memory kill counted in its cgroup: systemd-oomd (it kills whole groups), a parent, or a kill -9"
    if (exit.signal !== null) return "a crash: its report (crash-<time>.txt) is beside debug.txt, and the backtrace on its stderr"
    return null
}

function field(box: string, key: string): string | null {
    const line = box.split("\n").find(l => l.startsWith(`${key}: `))
    return line ? line.slice(key.length + 2) : null
}

function oomKills(group: string): number | null {
    const events = `${group}/memory.events`
    if (!existsSync(events)) return null
    const line = readFileSync(events, "utf8").split("\n").find(l => l.startsWith("oom_kill "))
    return line ? Number(line.split(" ")[1]) : null
}
