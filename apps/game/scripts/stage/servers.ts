import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { join, relative } from "node:path"
import { Terra } from "../../../cli/src/terra"

type Server = {
    readonly root: string
    /** Where it's staged, in .output. */
    readonly into: string
    /** Whether the Online tab shows it, by its game.json. */
    readonly listed: boolean
}

/** What of a prepared server runs: .terra's build, manifest and assets point nowhere outside it. The key last: with it, the copy's whole. */
const RUNS = ["package.json", "server.config.ts", "README.md", ".terra/build", ".terra/assets", ".terra/manifest.json", ".terra/prepared.key"] as const

/**
 * Servers — the game's own server folder (apps/game/server: its official TypeScript mods, run in every world given no
 * other) and the games it ships (registry/servers), each prepared from source by the staged engine, then only what
 * runs copied into the runtime tree. One that's as it was prepared is left alone, there and here.
 */
export function Servers(opts: { root: string; fresh: boolean; draw: boolean }) {
    const out = join(opts.root, ".output")
    // The bake's engine starts the sidecar as TERRA_CLI: terral, the source one, except on Windows, which can't start
    // a shell script; there it's the terra.exe built beside the engine (sidecar/terra.cpp's locate)
    const built = join(out, "bin", "terra.exe")
    process.env.TERRA_CLI = existsSync(built) ? built : join(opts.root, "apps/cli/bin/terral")
    const terra = Terra({ exec: process.execPath, engine: join(out, "bin") })

    async function run(): Promise<void> {
        const servers = found()
        const left: string[] = []
        // all of them first: each then takes what the ones before it have just drawn
        if (opts.draw) for (const s of servers) for (const area of ["art", "build"]) rmSync(join(s.root, ".terra", area), { recursive: true, force: true })
        for (const [i, server] of servers.entries()) {
            const started = performance.now()
            const name = relative(opts.root, server.root)
            share(server, servers.slice(0, i))
            // From inside the folder, as terra prepare runs there: the bundler names each source from where it's run
            process.chdir(server.root)
            const prepared = await terra.projects.server(server.root).prepare(opts.fresh ? { again: "bake" } : {})
            if (prepared.made) console.log(`stage: prepared ${name} in ${((performance.now() - started) / 1000).toFixed(1)} s`)
            else left.push(name)
            copy(server)
            if (server.listed) list(server, prepared.config)
        }
        process.chdir(opts.root)
        if (left.length > 0) console.log(`stage: ${left.length} of ${servers.length} servers unchanged`)
    }

    /** Every server that ships, the game's own first; a game no longer here goes from the runtime tree. */
    function found(): Server[] {
        const games = join(opts.root, "registry/servers")
        const names = readdirSync(games, { withFileTypes: true }).filter(e => e.isDirectory()).map(e => e.name).sort()
        const ready = names.filter(name => {
            if (existsSync(join(games, name, "server.config.ts"))) return true
            // a game still being designed (only its game.md) isn't a server yet: said, and left out
            console.error(`stage: registry/servers/${name} has no server.config.ts yet, not staged`)
            return false
        })
        const staged = join(out, "servers")
        mkdirSync(staged, { recursive: true })
        for (const name of readdirSync(staged)) if (!ready.includes(name)) rmSync(join(staged, name), { recursive: true, force: true })
        return [
            { root: join(opts.root, "apps/game/server"), into: join(out, "server"), listed: false },
            ...ready.map(name => ({ root: join(games, name), into: join(staged, name), listed: true })),
        ]
    }

    /**
     * A server never prepared here starts from the art the ones before it drew (.terra/art, each picture named by what
     * it's drawn from): they run many of the same mods, and drawing them is most of a first stage.
     */
    function share(server: Server, before: readonly Server[]): void {
        const art = join(server.root, ".terra/art")
        if (existsSync(art)) return
        for (const other of before) if (existsSync(join(other.root, ".terra/art"))) cpSync(join(other.root, ".terra/art"), art, { recursive: true })
    }

    /** What runs, copied unless it's the same already. */
    function copy(server: Server): void {
        const key = (root: string) => existsSync(join(root, ".terra/prepared.key")) ? readFileSync(join(root, ".terra/prepared.key"), "utf8") : null
        if (!opts.fresh && key(server.into) === key(server.root)) return
        rmSync(server.into, { recursive: true, force: true })
        mkdirSync(join(server.into, ".terra"), { recursive: true })
        for (const part of RUNS) if (existsSync(join(server.root, part))) cpSync(join(server.root, part), join(server.into, part), { recursive: true })
    }

    /** What the menu reads of a game (shell/bridge/games.h): its title and world code, its line from package.json. */
    function list(server: Server, config: { readonly title: string; readonly code: string }): void {
        const pkg = JSON.parse(readFileSync(join(server.root, "package.json"), "utf8")) as { description?: string }
        const text = JSON.stringify({ title: config.title, description: pkg.description ?? "", system: config.code }, null, 4)
        const path = join(server.into, "game.json")
        if (!existsSync(path) || readFileSync(path, "utf8") !== text) writeFileSync(path, text)
    }

    return { run: run }
}
