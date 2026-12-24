import { status } from "@arcforge/arcline"
import { relative } from "node:path"
import type { TerraT } from "../../terra"
import { flags, type Args } from "../args"
import type { PresentationT } from "../presentation"

/**
 * terra view [folder] [--match text] [--out dir] [--render] [--json] — every scene the nearest project's mods declare
 * (content.scenes), laid without the game, checked, and drawn: a plan from the sky, one over each floor, and two
 * isometric views, into .terra/view/<scene>/. `--render`: each scene's named views (scene.view) drawn by the game
 * itself too, on a display of its own. Fails (exit 1) when any scene fails its check, after drawing it.
 */
export function ViewCommand(opts: { terra: TerraT; presentation: PresentationT }) {
    const p = opts.presentation

    async function run(args: Args): Promise<number> {
        flags.only(args, ["match", "out", "json", "render"])
        const seen = await opts.terra.view.look(args.positional[0] ?? ".", { match: flags.value(args, "match") ?? null, out: flags.value(args, "out") ?? null, render: flags.on(args, "render") })
        const failed = seen.scenes.some(s => s.problems.length > 0)
        if (p.mode.machine) {
            p.emit(JSON.stringify({ scenes: seen.scenes, logs: seen.logs }))
            return failed ? 1 : 0
        }
        for (const l of seen.logs) p.line(`  ${p.renderer.c.dim(`${l.mod}:`)} ${l.text}`)
        for (const s of seen.scenes) {
            const sums = `${s.buildings} buildings, ${s.openings} openings, ${s.things} things, ${s.blocks} blocks`
            p.line(status(p.renderer, s.problems.length ? "fail" : "ok", s.name, s.problems.length ? `${s.problems.length} problems · ${sums}` : `sound · ${sums}`))
            for (const problem of s.problems) p.line(`  ${problem}`)
            for (const [view, file] of Object.entries(s.pictures)) p.line(`  ${view.padEnd(10)} ${p.renderer.c.dim(relative(process.cwd(), file))}`)
        }
        return failed ? 1 : 0
    }

    return { run: run }
}
