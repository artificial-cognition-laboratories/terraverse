import { status } from "@arcforge/arcline"
import { relative } from "node:path"
import { err } from "../../errors"
import type { TerraT } from "../../terra"
import type { Filmed } from "../../terra/film"
import { flags, type Args } from "../args"
import type { PresentationT } from "../presentation"

/**
 * terra film check|sheet|draft|render [name] — the films the nearest project's mods declare (content.films): checked
 * without the game; or shot by it, on a display of its own, as a sheet of stills, a rough cut, or the film. `terra film
 * photo <name>/<shot>@<seconds>` takes one frame. All into .terra/film/<film>/. Fails (exit 1) on what a check finds.
 */
export function FilmCommand(opts: { terra: TerraT; presentation: PresentationT }) {
    const p = opts.presentation
    const film = opts.terra.film

    const verbs: Record<string, (args: Args, name: string | null) => Promise<readonly Filmed[]>> = {
        async check(args, name) {
            flags.only(args, ["json"])
            return film.check(".", name)
        },
        async sheet(args, name) {
            flags.only(args, ["shot", "json"])
            return [await film.sheet(".", name, { shot: flags.value(args, "shot") ?? null })]
        },
        async draft(args, name) {
            flags.only(args, ["shot", "json"])
            return [await film.draft(".", name, { shot: flags.value(args, "shot") ?? null })]
        },
        async render(args, name) {
            flags.only(args, ["shot", "size", "fps", "blur", "clean", "json"])
            const stock = { size: sizeOf(flags.value(args, "size") ?? "1920x1080"), fps: whole(args, "fps", 60, 120), sub: whole(args, "blur", 1, 64), graphics: !flags.on(args, "clean") }
            return [await film.render(".", name, { stock: stock, shot: flags.value(args, "shot") ?? null })]
        },
        async photo(args, name) {
            flags.only(args, ["size", "blur", "clean", "json"])
            const [, which, shot, at] = /^(.+)\/([^/@]+)@([\d.]+)$/.exec(name ?? "") ?? []
            if (!which || !shot || !at) throw err("USAGE", { detail: "terra film photo <film>/<shot>@<seconds>" })
            return [await film.photo(".", which, { shot: shot, seconds: Number(at), size: sizeOf(flags.value(args, "size") ?? "2560x1440"), blur: whole(args, "blur", 1, 256), clean: flags.on(args, "clean") })]
        },
    }

    async function run(args: Args): Promise<number> {
        const [verb, name] = args.positional
        const does = verb === undefined ? undefined : verbs[verb]
        if (!does) throw err("USAGE", { detail: "terra film check|sheet|draft|render [name], or terra film photo <film>/<shot>@<seconds>" })
        const made = await does(args, name ?? null)
        const failed = made.some(f => f.problems.length > 0)
        if (p.mode.machine) {
            p.emit(JSON.stringify({ films: made }))
            return failed ? 1 : 0
        }
        for (const f of made) {
            const long = f.seconds ? `${f.seconds.toFixed(1)} s` : ""
            p.line(status(p.renderer, f.problems.length ? "fail" : "ok", f.film, [f.problems.length ? `${f.problems.length} problems` : "sound", long].filter(Boolean).join(" · ")))
            for (const problem of f.problems) p.line(`  ${problem}`)
            for (const file of f.files) p.line(`  ${p.renderer.c.dim(relative(process.cwd(), file))}`)
        }
        return failed ? 1 : 0
    }

    return { run: run }
}

function sizeOf(text: string) {
    const [, w, h] = /^(\d+)x(\d+)$/.exec(text) ?? []
    // (even: what video's colours are kept at)
    if (!w || !h || Number(w) % 2 || Number(h) % 2 || Number(w) < 160 || Number(h) < 90) throw err("USAGE", { detail: `--size is <width>x<height>, both even, not ${text}` })
    return { w: Number(w), h: Number(h) }
}

function whole(args: Args, flag: string, otherwise: number, most: number): number {
    const n = Number(flags.value(args, flag) ?? otherwise)
    if (!Number.isInteger(n) || n < 1 || n > most) throw err("USAGE", { detail: `--${flag} is a whole number, 1 to ${most}` })
    return n
}
