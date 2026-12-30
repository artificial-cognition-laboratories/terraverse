import { existsSync, mkdtempSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { dirname, join } from "node:path"
import { err } from "../../errors"
import type { PreparedServer } from "../project"
import type { SavedWorld } from "../worlds"
import type { RunningT } from "../running"
import { fit, type Fitted } from "../body/fit"
import { lines } from "./lines"
import { Blackbox } from "./blackbox"
import { BakeKey } from "./baked"

/** How it runs: a dedicated server with no window, or the game, straight into the universe. */
export type EngineMode = "server" | "game"

export type EngineRun = {
    mode: EngineMode
    /** Where a dedicated server listens. The game plays alone. */
    port: number
    /** A server nobody has been in for this many seconds stops by itself. Unsaid, it never does. */
    closeWhenEmpty?: number
    /** The game as another player of this machine: its own sign-in and Chromium cache. */
    profile?: string
    /** Each line it prints, instead of the terminal. */
    output?: (line: string) => void
    /** Where it draws, when not the desktop (terra view --render): settings of its own, its environment, its command wrapped. */
    elsewhere?: { config: string; env: Record<string, string | undefined>; wrap: (command: string[]) => string[] }
} & EngineUniverse

/** What it opens: a prepared server's universe, or a clean one from a world code. */
export type EngineUniverse =
    | {
        /** Only a prepared server: the engine reads its .terra/, and makes its universe from its system. */
        server: PreparedServer
        /** Where the universe is saved. */
        world: string
    }
    | {
        /** A world code alone: its universe, with no mods, kept with the game's others. */
        code: string
    }
    | {
        /** A world the player has (the game's Play list): it keeps its own code. */
        saved: SavedWorld
        /** Its own server folder, prepared; null runs the game's, as the game does. */
        server: PreparedServer | null
    }
    | {
        /** A world the player has, opened as the game opens it: its own server folder as last prepared, never again. */
        resumed: SavedWorld
    }
    | {
        /** A server already running on this machine, joined by its ref: its secret is the game's to look up. */
        joined: string
    }

/** A universe the engine opens itself, and so can serve. */
export type HostedUniverse = Exclude<EngineUniverse, { code: string } | { joined: string }>

/** One running engine. */
export type EngineProcess = {
    /** Its exit code, once it's stopped. */
    readonly exited: Promise<number>
    /** Ask it to stop: it saves, stops its sidecar and exits. */
    stop(): void
    /** A server's run secret, which admits whoever holds it from this machine (its bodies); null for the game. */
    readonly secret: string | null
}

/** A body joining a server on this machine (sprint 126): the game with no window. */
export type EngineBody = {
    port: number
    /** Its player's name. */
    name: string
    /** The server's run secret, by the environment: what admits it. */
    secret: string
    /** What it senses, can do and may know. */
    fit: Fitted
}

/** A body's process: its wire is its stdin and stdout, a JSON line each way; stderr is its log. */
export type BodyProcess = Bun.Subprocess<"pipe", "pipe", "pipe">

/** The signals that ask terra to stop, other than Ctrl-C: passed on to the engine. */
export const STOPS = ["SIGTERM", "SIGHUP"] as const

/** What each mode adds to the engine's command line. */
const MODES: Record<EngineMode, (port: number) => string[]> = {
    server: port => ["--server", "--port", String(port)],
    // played alone, as its admin: the game's singleplayer has every permission
    game: () => ["--go"],
}

/**
 * Engine — the game's engine: a dedicated server, or the game itself. `bin` is the folder it's
 * in: beside terra when installed, or a build tree's for terra run from source (terral).
 */
export function Engine(opts: {
    bin: string
    /** Where a server it starts is recorded, for the game to list and join. */
    running: RunningT
}) {
    /**
     * The engine in its folder. An installed version starts it through its `terraverse`
     * wrapper, one folder up, which finds its bundled libraries first; the build tree has
     * none, and runs it as it is.
     */
    function binary(): string {
        const bin = opts.bin
        const wrapper = `${dirname(bin)}/terraverse`
        if (process.platform !== "win32" && existsSync(wrapper)) return wrapper
        const path = `${bin}/${process.platform === "win32" ? "terraverse.exe" : "terraverse"}`
        if (!existsSync(path)) throw err("ENGINE_MISSING", { detail: `nothing at ${path}` })
        return path
    }

    // what a bake is made from, so one that would make the same is skipped: the engine itself, not its wrapper
    const keys = BakeKey({ bin: `${opts.bin}/${process.platform === "win32" ? "terraverse.exe" : "terraverse"}`, share: dirname(opts.bin) })

    function start(e: EngineRun): EngineProcess {
        // what it was doing, for when it dies unasked: a SIGKILL leaves it nothing else (blackbox.ts)
        const box = Blackbox()
        const args = [
            // (a server that's joined is reached from the menu, as one is by hand)
            ...("joined" in e ? [] : MODES[e.mode](e.port)),
            ...(e.closeWhenEmpty === undefined ? [] : ["--close-when-empty", String(e.closeWhenEmpty)]),
            ...(e.profile ? ["--profile", e.profile] : []),
            ...(e.elsewhere ? ["--config", e.elsewhere.config] : []),
            "--gameid", "terraverse",
            ...universe(e),
        ]
        // a server's run: its secret admits players from this machine (online/local.h); through
        // the environment, never the command line, which anyone here can read
        const run = e.mode === "server" && hosted(e) ? opts.running.prepare() : null
        const base = e.elsewhere?.env ?? process.env
        const env = run ? { ...base, ...box.env, TERRA_LOCAL_SECRET: run.secret, ...(run.owner ? { TERRA_OWNER: run.owner } : {}) } : { ...base, ...box.env }
        const command = (e.elsewhere?.wrap ?? (c => c))([binary(), ...args])
        // SIGTERM, not SIGINT: the game's Chromium takes Ctrl-C for itself and never passes it on
        const output = e.output
        const proc = output
            ? Bun.spawn(command, { env: env, stdin: "ignore", stdout: "pipe", stderr: "pipe" })
            : Bun.spawn(command, { env: env, stdio: ["inherit", "inherit", "inherit"] })
        const read = output && proc.stdout instanceof ReadableStream && proc.stderr instanceof ReadableStream
            ? Promise.all([lines(proc.stdout, output), lines(proc.stderr, output)])
            : Promise.resolve()
        const exited = read.then(() => proc.exited).then(code => {
            const verdict = box.verdict({ code: code, signal: proc.signalCode ?? null })
            if (verdict) for (const line of verdict.split("\n")) (output ?? ((l: string) => console.error(l)))(line)
            return code
        })
        if (run && hosted(e)) {
            const done = opts.running.started({
                ...recorded(e),
                port: e.port,
            }, { pid: proc.pid, secret: run.secret, owner: run.owner })
            void exited.finally(done)
        }
        return { exited: exited, stop: () => proc.kill("SIGTERM"), secret: run ? run.secret : null }
    }

    /** A body, joining the server at `port` on this machine (client/app/headless). */
    function body(b: EngineBody): BodyProcess {
        return Bun.spawn([binary(), "--body", "--address", "127.0.0.1", "--port", String(b.port), "--name", b.name, "--fit", fit.engine(b.fit)], {
            env: { ...process.env, TERRA_LOCAL_SECRET: b.secret },
            stdin: "pipe",
            stdout: "pipe",
            stderr: "pipe",
        })
    }

    /** Run it until it stops, in this terminal. Its exit code. */
    async function run(e: EngineRun): Promise<number> {
        const engine = start(e)
        // Ctrl-C reaches the engine too, in our process group: it saves and exits, and we
        // wait for that rather than leaving it behind. A stop sent to terra alone (Fleet, a
        // service manager) is passed on, so the engine is never orphaned.
        const ignore = () => {}
        const pass = () => engine.stop()
        process.on("SIGINT", ignore)
        for (const signal of STOPS) process.on(signal, pass)
        try {
            return await engine.exited
        } finally {
            process.off("SIGINT", ignore)
            for (const signal of STOPS) process.off(signal, pass)
        }
    }

    /**
     * A prepared server folder's blocks and items drawn by the engine into what the game reads, its
     * .terra/assets (sprint 198): the engine boots the folder's content with no window, as a world
     * would, on a scratch world of its own, and draws every texture and every item's pictures once.
     */
    async function bake(folder: string): Promise<"baked" | "unchanged"> {
        const key = keys.of(folder)
        if (keys.current(folder, key)) return "unchanged"
        const world = mkdtempSync(join(tmpdir(), "terra-bake-"))
        // (none of the player's settings: what's drawn is the server's alone)
        writeFileSync(join(world, "none.conf"), "")
        try {
            const proc = Bun.spawn([binary(), "--bake", "--config", join(world, "none.conf"), "--gameid", "terraverse",
                "--world", join(world, "world"), "--world-code", BAKE_CODE, "--server-folder", folder], {
                // the sidecar it starts is inside this bake: it must never start another (BAKING)
                env: { ...process.env, [BAKING]: "1" },
                stdin: "ignore", stdout: "pipe", stderr: "pipe",
            })
            const [out, error, code] = await Promise.all([new Response(proc.stdout).text(), new Response(proc.stderr).text(), proc.exited])
            if (code !== 0) {
                const said = `${out}\n${error}`.split("\n").filter(l => /ERROR|bake:/.test(l)).slice(-12).join("\n")
                throw err("ASSETS_NOT_BAKED", { detail: `${folder}: the engine exited ${code}\n${said}`, context: { folder: folder } })
            }
            keys.keep(folder, key)
            return "baked"
        } finally {
            rmSync(world, { recursive: true, force: true })
        }
    }

    return {
        start: start,
        run: run,
        body: body,
        bake: bake,
        /** The folder the engine's data is in, one up from bin: world/, textures/, matter/. */
        share: dirname(opts.bin),
    }
}

export type EngineT = ReturnType<typeof Engine>

/** Set on a bake's engine, so the sidecar it starts knows the assets are being baked, by it. */
export const BAKING = "TERRA_BAKING"

/** Any world will do for a bake: what's drawn is the server's, not a world's. */
const BAKE_CODE = "TF30.dGVycmE"

/** What each universe adds to the engine's command line. */
function universe(e: EngineUniverse): string[] {
    if ("code" in e) return ["--world-code", e.code]
    if ("joined" in e) return ["--join", e.joined]
    if ("saved" in e) return ["--world", e.saved.path, ...(e.server ? ["--server-folder", e.server.root] : [])]
    if ("resumed" in e) return ["--world", e.resumed.path, ...(e.resumed.server ? ["--server-folder", e.resumed.server] : [])]
    return ["--world", e.world, "--world-code", e.server.config.code, "--server-folder", e.server.root]
}

function hosted<T extends EngineUniverse>(e: T): e is T & HostedUniverse {
    return !("code" in e) && !("joined" in e)
}

/** A server's running/ record: what the game lists it as. */
function recorded(e: HostedUniverse): { title: string; mods: string[]; server: string } {
    if ("saved" in e) return { title: e.saved.title, mods: e.server ? e.server.mods.map(m => m.name) : [], server: e.saved.path }
    // its mods are whatever it was last prepared with: unread, as the game leaves them
    if ("resumed" in e) return { title: e.resumed.title, mods: [], server: e.resumed.path }
    return { title: e.server.title, mods: e.server.mods.map(m => m.name), server: e.server.root }
}
