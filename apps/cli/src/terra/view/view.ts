import { mkdirSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { err } from "../../errors"
import { png } from "../../image"
import { Grid, Placed } from "../../runtime/api/game/scene"
import { DryRun, type DryLog } from "../art/dry"
import type { ScratchT } from "../dev/scratch"
import type { ProjectsT } from "../project"
import { iso, plan } from "./draw"
import type { EngineT } from "../engine"
import { Render } from "./render"

/** One scene seen: what the check says of it, and its pictures, by view. */
export type Seen = {
    readonly name: string
    readonly problems: readonly string[]
    readonly blocks: number
    readonly buildings: number
    readonly openings: number
    readonly things: number
    readonly pictures: Readonly<Record<string, string>>
}

/**
 * View — the scenes a project's mods declare, laid without the game and checked: each one described at the origin,
 * laid into memory, put to its check, and drawn as a plan from the sky, a plan cut over each floor any building has,
 * and isometric views from the south-west and the north-east. Its mods are loaded as `terra prepare` loads them.
 * With `render`, each scene that passes its check and names views (scene.view) is drawn from them by the game itself.
 */
export function View(opts: { projects: ProjectsT; scratch: ScratchT; engine: EngineT }) {
    const dry = DryRun({ art: { kind: "baked" } })
    const renderer = Render({ engine: opts.engine })

    async function look(from: string, e: { match: string | null; out: string | null; render?: boolean }): Promise<{ root: string; scenes: Seen[]; logs: DryLog[] }> {
        const project = opts.projects.find(from)
        const server = await opts.scratch.serverOf(project, { in: null })
        const prepared = await server.prepare()
        const loaded = await dry.load(prepared.manifest)
        const decls = loaded.scenes.filter(d => e.match === null || d.name.includes(e.match))
        if (!decls.length) throw err("SCENE_UNKNOWN", { detail: e.match ? `no scene declared matches ${e.match}` : "the project's mods declare no scenes" })
        const out = e.out ?? join(project.root, ".terra", "view")
        const scenes: Seen[] = []
        for (const d of decls) {
            const scene = Placed({ world: Grid(), decl: d, at: [0, 0, 0], lib: loaded.lib })
            const seen = see(d.name, scene, out)
            // drawn by the game only once it's sound: a scene that fails its check would refuse to build there
            const rendered = e.render && !seen.problems.length
                ? await renderer.render({ scene: d.name, views: scene.views, server: prepared, out: dirOf(out, d.name) })
                : {}
            scenes.push({ ...seen, pictures: { ...seen.pictures, ...rendered } })
        }
        return { root: project.root, logs: loaded.logs, scenes: scenes }
    }

    function see(name: string, scene: ReturnType<typeof Placed>, out: string): Seen {
        const grid = scene.model()
        const problems = scene.check()
        const dir = dirOf(out, name)
        mkdirSync(dir, { recursive: true })
        // a plan from the sky, and one cut over each floor any building has (its walls' first rows standing, its rooms open)
        const ground = scene.whole.min[1]
        const floors = [...new Set(scene.buildings.flatMap(b => b.storeys.map(s => s.base)))].sort((a, b) => a - b)
        const drawn: Record<string, ReturnType<typeof plan>> = { plan: plan(grid, scene), sw: iso(grid, "sw"), ne: iso(grid, "ne") }
        for (const f of floors) drawn[`floor-${f}`] = plan(grid, scene, { below: ground + f + 3, above: ground + f + 1 })
        const pictures: Record<string, string> = {}
        for (const [view, pic] of Object.entries(drawn)) {
            const file = join(dir, `${view}.png`)
            writeFileSync(file, png.encode(pic.raster))
            pictures[view] = file
        }
        return { name: name, problems: problems, blocks: grid.size, buildings: scene.buildings.length, openings: scene.openings.length, things: scene.things.length, pictures: pictures }
    }

    return { look: look }
}

export type ViewT = ReturnType<typeof View>

const dirOf = (out: string, scene: string) => join(out, scene.replace(":", "."))
