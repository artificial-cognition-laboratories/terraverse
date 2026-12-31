import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { Key, type DigestsT } from "../../../cli/src/terra/inputs"

/** One thing the engine makes for itself, kept in the runtime tree. */
type Bake = {
    readonly name: string
    /** The engine's flag, given `into`. */
    readonly flag: string
    /** Where it's made, in .output. */
    readonly into: string
    /** What it leaves there, `into` itself when it fills the folder: gone, it's made again. */
    readonly leaves: string
    /** What it's made from: staged folders, and the engine's digest of the sources that make it (BakeSources.cmake). */
    readonly from: readonly string[]
    readonly sources: string
}

const BAKES: readonly Bake[] = [
    // The motion store (library/universe/entities/figure/src/baked.h): its JSON read once, here, into the one file the
    // game reads at launch
    { name: "the motion store", flag: "--bake-motion", into: "games/terraverse/motion", leaves: "motion.bin", from: ["games/terraverse/motion"], sources: "motion" },
    // Every material's texture, painted from its matter (library/universe/matter/look): the blocks registry.cpp makes
    // from the tables name them
    { name: "the materials", flag: "--bake-materials", into: "games/terraverse/textures/materials", leaves: ".", from: ["matter"], sources: "bake" },
]

/** Beside what was made, so they're lost together. */
const KEPT = "stage.key"

/**
 * Bakes — what the engine makes for the runtime tree, each made again only when what it's made from changes. Staged
 * before a build there's no engine: the game then refuses to start, or draws the missing texture, until staged again.
 */
export function Bakes(opts: { root: string; digests: DigestsT; fresh: boolean }) {
    const out = join(opts.root, ".output")
    const engine = join(out, "bin", process.platform === "win32" ? "terraverse.exe" : "terraverse")

    async function run(): Promise<void> {
        if (!existsSync(engine)) return
        // The sky's galaxy (planetarium/space/picture.h), so a player's first world isn't made beside it. The engine
        // names it by its version, and skips one that's there
        await start("the galaxy", "--bake-galaxy", join(out, "client"))
        for (const bake of BAKES) await one(bake)
    }

    async function one(bake: Bake): Promise<void> {
        const into = join(out, bake.into)
        const kept = join(into, KEPT)
        const key = keyOf(bake)
        if (!opts.fresh && existsSync(join(into, bake.leaves)) && existsSync(kept) && readFileSync(kept, "utf8") === key) return
        rmSync(kept, { force: true })
        // a folder it fills is only what it makes now: a material that's gone leaves no texture
        rmSync(join(into, bake.leaves === "." ? "" : bake.leaves), { recursive: true, force: true })
        mkdirSync(into, { recursive: true })
        await start(bake.name, bake.flag, into)
        writeFileSync(kept, key)
    }

    function keyOf(bake: Bake): string {
        const key = Key({ digests: opts.digests })
        const sources = `${engine}.${bake.sources}`
        // (an engine built before it said what it's made from is known only by its whole self)
        key.file("engine", existsSync(sources) ? sources : engine)
        for (const dir of bake.from) key.tree(dir, join(out, dir), new Set([`/${KEPT}`, `/${bake.leaves}`]))
        return key.end()
    }

    async function start(name: string, flag: string, into: string): Promise<void> {
        const started = performance.now()
        const code = await Bun.spawn([engine, flag, into], { stdio: ["ignore", "inherit", "inherit"] }).exited
        if (code !== 0) throw new Error(`${name}: ${flag} exited ${code}`)
        const seconds = Math.round((performance.now() - started) / 1000)
        if (seconds > 0) console.log(`stage: ${name} in ${seconds} s`)
    }

    return { run: run }
}
