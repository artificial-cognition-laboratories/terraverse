// The dev loop: rebuild the engine, serve the UI with hot reload, and run the
// game against the dev server. Extra arguments go to the engine (e.g. --go).
// A second game alongside the first, as another player:
//     bun dev --profile two
// It shares the first one's UI server, and signs in on its own.
// A lab in place of the menu (bun dev:terragen is `bun dev --lab terragen`, bun dev:floragen and dev:faunagen the same): what it saves
// into a tuning.json is put in its one form and its header made at once (bun gen:tuning).

import { Blackbox } from "../../cli/src/terra/engine/blackbox"
import { watch } from "node:fs"
import { Glob } from "bun"

const root = `${import.meta.dir}/../../..`
const ui = `${root}/apps/game/src/client/app/shell/interface`
const devUrl = "http://localhost:5173"
// Accounts and friends come from the local ArcLabs stack (`arc status` in
// ../arclabs lists it); ARCLABS_URL points elsewhere, e.g. production.
const arclabsUrl = process.env.ARCLABS_URL ?? "http://localhost:3099"

// Builds in this tree take turns on one lock (see apps/game/scripts/build.sh).
const locked = (cmd: string[]) => ["flock", `${root}/.output/build.lock`, ...cmd]

async function run(cmd: string[], cwd: string, label: string) {
    const started = performance.now()
    const code = await Bun.spawn(cmd, { cwd: cwd, stdio: ["inherit", "inherit", "inherit"] }).exited
    if (code !== 0) throw new Error(`${cmd.join(" ")} exited with ${code}`)
    console.log(`dev: ${label} ${((performance.now() - started) / 1000).toFixed(2)}s`)
}

async function waitFor(url: string, timeoutMs: number) {
    const deadline = Date.now() + timeoutMs
    while (Date.now() < deadline) {
        const up = await fetch(url).then(() => true, () => false)
        if (up) return
        await Bun.sleep(200)
    }
    throw new Error(`UI dev server did not come up at ${url} within ${timeoutMs}ms`)
}

// what the game was doing, for when it dies unasked: a SIGKILL leaves it nothing else
const box = Blackbox()

async function launchGame(args: string[]) {
    const deadline = Date.now() + 120_000
    const binary = `${root}/.output/bin/terraverse`
    while (true) {
        try {
            return Bun.spawn(["./.output/bin/terraverse", "--shell-url", devUrl, "--arclabs-url", arclabsUrl, ...args], {
                cwd: root,
                env: { ...process.env, ...box.env },
                stdio: ["inherit", "inherit", "pipe"],
            })
        } catch (error) {
            // Another terminal may be linking the same executable. Linux
            // refuses to exec it until the writer closes the file.
            if (error instanceof Error && "code" in error) {
                const linking = error.code === "ETXTBSY" ||
                    (error.code === "EACCES" && Bun.file(binary).size === 0)
                if (linking) {
                    if (Date.now() >= deadline)
                        throw new Error(`Timed out waiting for ${binary} to finish linking`, { cause: error })
                    await Bun.sleep(250)
                    continue
                }
            }
            throw error
        }
    }
}

await Bun.$`mkdir -p ${root}/.output`
if (!(await Bun.file(`${root}/.output/build/CMakeCache.txt`).exists()))
    await run(locked(["cmake", "-S", "apps/game", "-B", ".output/build", "-DRUN_IN_PLACE=TRUE"]), root, "configure")
// CMake regenerates its build files when CMake inputs change.
// (no link-time optimisation here: that's most of a rebuild's wait; a release has its own)
await run(locked(["cmake", "-S", "apps/game", "-B", ".output/build", "-DRUN_IN_PLACE=TRUE", "-DENABLE_LTO=FALSE"]), root, "configure")
await run(["bash", "apps/game/scripts/build.sh", "-j8"], root, "engine build")
await run(locked(["bash", "apps/game/scripts/stage-runtime.sh"]), root, "runtime staging")
if (!(await Bun.file(`${ui}/node_modules/.bin/vite`).exists()))
    await run(["bun", "install"], ui, "UI dependencies")

// Another game's dev loop may already serve the UI: share it rather than fail
// on the port. (It goes away when that game closes.)
const serving = await fetch(devUrl).then(() => true, () => false)
// vite itself, not `bun run dev`: stopping it is how every session ends, and the script wrapper
// reported that as a failure ("script dev exited with code 143")
// (--logLevel warn: its banner and per-update lines are noise here; a broken build still prints)
const vite = serving ? null : Bun.spawn(["./node_modules/.bin/vite", "--port", "5173", "--strictPort", "--logLevel", "warn"], { cwd: ui, stdio: ["ignore", "inherit", "inherit"] })
if (serving) console.log(`dev: sharing the UI server already at ${devUrl}`)
let game: ReturnType<typeof Bun.spawn> | null = null
// what keeps the loop alive besides the game: closed when it ends, or the script never exits
const watchers: ReturnType<typeof watch>[] = []
const stop = () => {
    game?.kill("SIGINT") // lets the engine shut Chromium down cleanly
    vite?.kill()
    for (const w of watchers) w.close()
}
// Ctrl-C with the game already gone (or a second Ctrl-C): nothing left to wait for, so go
const interrupted = () => {
    if (!game || game.exitCode !== null || game.signalCode !== null || game.killed) {
        stop()
        process.exit(130)
    }
    stop()
}
process.on("SIGINT", interrupted)
process.on("SIGTERM", interrupted)

/**
 * The engine's stderr, without what a dev session needn't read: its ACTION lines (they stay in
 * the dev home's cache/logs/debug.txt; terra and the checks still read them from a server's
 * stderr) and Chromium's one harmless complaint about Vulkan under Wayland. Errors and warnings
 * come through.
 */
async function show(stderr: ReadableStream<Uint8Array>) {
    const quiet = [/: ACTION\[/, /is not compatible with Vulkan/]
    const text = new TextDecoder()
    let rest = ""
    for await (const chunk of stderr) {
        const lines = (rest + text.decode(chunk, { stream: true })).split("\n")
        rest = lines.pop()!
        for (const line of lines)
            if (!quiet.some((q) => q.test(line))) process.stderr.write(line + "\n")
    }
    if (rest && !quiet.some((q) => q.test(rest))) process.stderr.write(rest + "\n")
}

// a lab's saves: each library's tuning.json, watched by its folder (the lab writes it by a rename)
if (process.argv.includes("--lab")) {
    const game = `${root}/apps/game`
    for await (const file of new Glob("library/**/tuning.json").scan({ cwd: game })) {
        const folder = `${game}/${file.slice(0, file.lastIndexOf("/"))}`
        let busy = false
        watchers.push(watch(folder, async (_, name) => {
            if (name !== "tuning.json" || busy) return
            busy = true
            const code = await Bun.spawn(["bun", "scripts/gen/tuning.ts"], { cwd: game, stdio: ["ignore", "inherit", "inherit"] }).exited
            if (code !== 0) console.error(`dev: bun gen:tuning failed on ${file} (exit ${code})`)
            busy = false
        }))
        console.log(`dev: watching ${file} for the lab's saves`)
    }
}

try {
    const uiStarted = performance.now()
    await waitFor(devUrl, 15_000)
    console.log(`dev: UI server ready in ${((performance.now() - uiStarted) / 1000).toFixed(2)}s`)
    const launched = await launchGame(process.argv.slice(2))
    game = launched
    const shown = show(launched.stderr)
    const code = await game.exited
    await shown
    // a game that goes away unasked says how (a signal, which, and why if it can be told) and
    // what it was doing; a clean quit says nothing
    const verdict = box.verdict({ code: code, signal: game.signalCode ?? null })
    if (verdict) console.error(verdict.split("\n").map(l => `dev: ${l}`).join("\n"))
    process.exitCode = code
} finally {
    stop()
}
