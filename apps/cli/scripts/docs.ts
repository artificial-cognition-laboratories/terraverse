// The docs' examples, typechecked against the types the engine runs (library/types): every ```ts block in
// apps/site/content/docs/mods marked `check` (```ts check) is a module of its own, with the globals of a
// mod's server half and a few names an example is handed (world, player, body, pos). One that fails names
// its page and line. The docs can't drift from the API again without this saying so.
import { mkdtempSync, readdirSync, readFileSync, rmSync, statSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join, relative, resolve } from "node:path"

const ROOT = resolve(import.meta.dir, "../../..")
const DOCS = join(ROOT, "apps/site/content/docs/mods")
const TYPES = join(ROOT, "library/types/index.d.ts")

// what an example is handed: the names its prose calls it by
const GIVEN = `
declare global {
    type ModDeclared = {
        store: { universe: { map: Structure; fired: number } }
        schedules: { cooled: { world: string; pos: Vec3 } }
    }
    interface ModSettings { kilnHeat: number; bricksOnly: boolean }
    const world: World
    const player: Player
    const body: Body
    const pos: Vec3
    const brazier: Vec3
    const gate: Vec3
    const nearest: Player
    const doorway: Area
    const spawnArea: Area
    const downed: Set<Player>
    const team: Player[]
    const x: number
    const z: number
    // the art and parts a page made further up
    const oak: ArtMaterial, bark: ArtMaterial, flint: ArtMaterial, hide: ArtMaterial
    const pickaxe: Shape, axe: Shape, anvil: Shape, pistol: Shape, waterGun: Shape, detonator: Shape, wheelShape: Shape, engineShape: Shape
    const putty: Texture
    const frame: PartType, hub: PartType
    // a mod's own helpers, as the prose names them
    function kilnInView(player: Player): Vec3 | null
    function light(world: World, pos: Vec3, heat: number): void
    function openKiln(player: Player, world: World, pos: Vec3): void
    function watch(world: World, pos: Vec3): void
    function range(n: number): number[]
    const points: { of(p: Player): number; spend(p: Player, n: number): void; add(p: Player, n: number): void }
}
export {}
`

type Example = { page: string; line: number; code: string }

function pages(dir: string): string[] {
    return readdirSync(dir).flatMap(name => {
        const path = join(dir, name)
        return statSync(path).isDirectory() ? pages(path) : name.endsWith(".md") ? [path] : []
    })
}

function examples(page: string): Example[] {
    const lines = readFileSync(page, "utf8").split("\n")
    const out: Example[] = []
    for (let i = 0; i < lines.length; i++) {
        if (lines[i]!.trim() !== "```ts check") continue
        const start = i + 1
        while (++i < lines.length && lines[i]!.trim() !== "```");
        out.push({ page: relative(ROOT, page), line: start + 1, code: lines.slice(start, i).join("\n") })
    }
    return out
}

const found = pages(DOCS).flatMap(examples)
const dir = mkdtempSync(join(tmpdir(), "terra-docs-"))
try {
    writeFileSync(join(dir, "given.d.ts"), GIVEN)
    // (a mod's own JSON: any shape)
    writeFileSync(join(dir, "json.d.ts"), `declare module "*.json" { const value: any; export default value }\n`)
    const files = found.map((e, i) => {
        const name = `example-${i}.ts`
        // (each its own module, run as a mod's code is: top-level await allowed)
        writeFileSync(join(dir, name), `/// <reference path="${TYPES}" />\n/// <reference path="./given.d.ts" />\nexport {}\n${e.code}\n`)
        return name
    })
    writeFileSync(join(dir, "tsconfig.json"), JSON.stringify({
        compilerOptions: { strict: true, noEmit: true, target: "es2022", module: "es2022", moduleResolution: "bundler", lib: ["es2022"], types: [], skipLibCheck: false },
        files: ["given.d.ts", "json.d.ts", ...files],
    }))
    const tsc = Bun.spawnSync(["bunx", "tsc", "-p", dir], { cwd: import.meta.dir, stdout: "pipe", stderr: "pipe" })
    const said = tsc.stdout.toString() + tsc.stderr.toString()
    // each error, back to its page and line (3 lines of preamble before the example's)
    const failed = said.split("\n").filter(l => l.includes("error TS")).map(l => {
        const m = /example-(\d+)\.ts\((\d+),\d+\): (.*)/.exec(l)
        if (!m) return l
        const e = found[Number(m[1])]!
        return `${e.page}:${e.line + Number(m[2]) - 4}: ${m[3]}`
    })
    if (failed.length > 0) {
        console.error(`docs: ${failed.length} error(s) in the examples:\n${failed.join("\n")}`)
        process.exit(1)
    }
    console.log(`docs: ${found.length} examples typecheck against library/types`)
} finally {
    rmSync(dir, { recursive: true, force: true })
}
