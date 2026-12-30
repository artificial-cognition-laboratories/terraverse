import { mkdirSync, rmSync, writeFileSync } from "node:fs"
import { join } from "node:path"
import { err } from "../../errors"
import { png } from "../../image"
import type { FilmDef, Report } from "../../runtime/api/film"
import { DryRun } from "../art/dry"
import type { ScratchT } from "../dev/scratch"
import type { EngineT } from "../engine"
import type { PreparedServer, ProjectsT } from "../project"
import { check } from "./check"
import { encoder, type Size } from "./encoder"
import { shoot, type Roll, type Stock } from "./shoot"
import { stills } from "./stills"

/** A film looked at or made: what's wrong with it, and what came of it. */
export type Filmed = { readonly film: string; readonly problems: readonly string[]; readonly files: readonly string[]; readonly seconds: number }
type Found = { readonly film: FilmDef; readonly server: PreparedServer; readonly dir: string; readonly problems: readonly string[]; readonly music: string | null }

/** What a sheet and a draft are shot on, and a photo; a render's its own. */
const SHEET: Stock = { size: { w: 1280, h: 720 }, fps: 30, sub: 1, graphics: true }
const DRAFT: Stock = { size: { w: 960, h: 540 }, fps: 24, sub: 1, graphics: true }
const MOMENTS = [0.02, 0.34, 0.66, 0.98]

/**
 * Film — the films a project's mods declare (content.films), checked without the game and shot by it (terra film):
 * a sheet of stills to judge the framing by, a rough cut to judge the pace by, the film itself, or one frame of it.
 * Everything's kept in the project's .terra/film/<film>/.
 */
export function Film(opts: { projects: ProjectsT; scratch: ScratchT; engine: EngineT }) {
    const dry = DryRun({ art: { kind: "baked" } })

    /** The films `match` names (its whole name, or part of it), checked. */
    async function find(from: string, match: string | null, assets: "bake" | "skip"): Promise<Found[]> {
        const project = opts.projects.find(from)
        const server = await opts.scratch.serverOf(project, { in: null })
        const prepared = await server.prepare({ assets: assets })
        const loaded = await dry.load(prepared.manifest)
        const exact = loaded.films.filter(f => f.name === match)
        const films = exact.length ? exact : loaded.films.filter(f => match === null || f.name.includes(match))
        if (!films.length) throw err("FILM_UNKNOWN", { detail: match ? `no film declared matches ${match}` : "the project's mods declare no films (content.films.create)" })
        return films.map(film => {
            const dir = join(project.root, ".terra", "film", film.name.replace(":", "."))
            mkdirSync(dir, { recursive: true })
            const track = film.music === null ? undefined : loaded.table.media.find(m => m.name.startsWith(`${film.music!.replace(":", "--music--")}.`))
            return { film: film, server: prepared, dir: dir, problems: check(film, loaded), music: track?.path ?? null }
        })
    }

    /** The one film `match` names, sound: what a shoot starts from. */
    async function one(from: string, match: string | null): Promise<Found> {
        const found = await find(from, match, "bake")
        if (found.length > 1) throw err("USAGE", { detail: `which film: ${found.map(f => f.film.name).join(", ")}?` })
        const [f] = found
        if (f!.problems.length) throw err("FILM_INVALID", { detail: `${f!.film.name}:\n${f!.problems.join("\n")}` })
        return f!
    }

    async function looked(from: string, match: string | null): Promise<Filmed[]> {
        return (await find(from, match, "skip")).map(f => ({ film: f.film.name, problems: f.problems, files: [], seconds: lengthOf(f.film) }))
    }

    /** Four moments of each shot on one picture, and each alone. */
    async function sheet(from: string, match: string | null, e: { shot: string | null }): Promise<Filmed> {
        const f = await one(from, match)
        const shots = shotsOf(f.film, e.shot)
        const rolls = shots.map((shot): Roll & { only: number[] } => {
            const last = Math.round(f.film.shots[shot]!.seconds * SHEET.fps) - 1
            return { shot: shot, out: join(f.dir, `${shot}.rgb`), only: [...new Set(MOMENTS.map(m => Math.round(m * last)))] }
        })
        const reports = await shoot({ engine: opts.engine, server: f.server, film: f.film, rolls: rolls, stock: SHEET, dir: f.dir })
        const files: string[] = []
        const rows = rolls.map(r => {
            const frames = stills.read(r.out, SHEET.size)
            rmSync(r.out)
            frames.forEach((frame, i) => files.push(kept(join(f.dir, `${r.shot}-${(r.only[i]! / SHEET.fps).toFixed(1)}s.png`), frame)))
            return frames
        })
        files.unshift(kept(join(f.dir, "sheet.png"), stills.sheet(rows, 3)))
        return { film: f.film.name, problems: said(reports), files: files, seconds: lengthOf(f.film) }
    }

    /** One frame, as a photo: `seconds` into a shot. */
    async function photo(from: string, match: string, e: { shot: string; seconds: number; size: Size; blur: number; clean: boolean }): Promise<Filmed> {
        const f = await one(from, match)
        shotsOf(f.film, e.shot)
        const stock: Stock = { size: e.size, fps: 60, sub: e.blur, graphics: !e.clean }
        const frame = Math.min(Math.round(e.seconds * stock.fps), Math.round(f.film.shots[e.shot]!.seconds * stock.fps) - 1)
        const out = join(f.dir, "photo.rgb")
        const reports = await shoot({ engine: opts.engine, server: f.server, film: f.film, rolls: [{ shot: e.shot, out: out, only: [frame] }], stock: stock, dir: f.dir })
        const [picture] = stills.read(out, stock.size)
        rmSync(out)
        return { film: f.film.name, problems: said(reports), files: [kept(join(f.dir, `photo-${e.shot}-${e.seconds}s.png`), picture!)], seconds: 0 }
    }

    /** The film, or with `shot` only that one's clip. */
    async function render(from: string, match: string | null, e: { stock: Stock; shot: string | null; as: string }): Promise<Filmed> {
        const f = await one(from, match)
        const video = encoder()
        const names = e.shot === null ? [...new Set(f.film.cut.map(c => c.shot))] : shotsOf(f.film, e.shot)
        const clips = Object.fromEntries(names.map(n => [n, join(f.dir, `${e.as}-${n}.mkv`)]))
        const rolls = names.map((n): Roll => ({ shot: n, out: join(f.dir, `${n}.pipe`) }))
        const rolling = await Promise.all(rolls.map(r => video.clip({ pipe: r.out, out: clips[r.shot]!, size: e.stock.size, fps: e.stock.fps })))
        // (an encoder that fails is heard here, as the game's writes to it fail too)
        const encoded = Promise.allSettled(rolling.map(r => r.done))
        let reports: Readonly<Record<string, Report>>
        try {
            reports = await shoot({ engine: opts.engine, server: f.server, film: f.film, rolls: rolls, stock: e.stock, dir: f.dir })
        } catch (error) {
            for (const r of rolling) r.drop()
            throw error
        } finally {
            const ends = await encoded
            for (const r of rolls) rmSync(r.out, { force: true })
            const bad = ends.find(r => r.status === "rejected")
            if (bad && !String(bad.reason).includes("(137)")) console.error(String(bad.reason))
        }
        const cuts = e.shot === null ? f.film.cut : [{ shot: e.shot, dissolve: 0 }]
        const out = join(f.dir, e.shot === null ? `${e.as}.mp4` : `${e.as}-${e.shot}.mp4`)
        const seconds = await video.cut({
            clips: cuts.map(c => ({ file: clips[c.shot]!, seconds: f.film.shots[c.shot]!.seconds, cut: c })),
            fps: e.stock.fps, fade: e.shot === null ? f.film.fade : { in: 0, out: 0 }, music: e.shot === null ? f.music : null, out: out,
        })
        return { film: f.film.name, problems: said(reports), files: [out], seconds: seconds }
    }

    return {
        check: looked,
        sheet: sheet,
        photo: photo,
        /** Small, sharp and quick: for the pace of the cut. */
        draft: (from: string, match: string | null, e: { shot: string | null }) => render(from, match, { stock: DRAFT, shot: e.shot, as: "draft" }),
        render: (from: string, match: string | null, e: { stock: Stock; shot: string | null }) => render(from, match, { ...e, as: "film" }),
    }
}

export type FilmT = ReturnType<typeof Film>

function shotsOf(film: FilmDef, shot: string | null): string[] {
    if (shot === null) return Object.keys(film.shots)
    if (!Object.hasOwn(film.shots, shot)) throw err("FILM_INVALID", { detail: `${film.name} has no shot ${JSON.stringify(shot)}: ${Object.keys(film.shots).join(", ")}` })
    return [shot]
}

const lengthOf = (film: FilmDef) => film.cut.reduce((s, c) => s + film.shots[c.shot]!.seconds - c.dissolve, 0)

function kept(file: string, picture: Parameters<typeof png.encode>[0]): string {
    writeFileSync(file, png.encode(picture))
    return file
}

/** What went wrong in the shooting, shot by shot. */
function said(reports: Readonly<Record<string, Report>>): string[] {
    return Object.entries(reports).flatMap(([shot, r]) => [
        ...(r.buried.length ? [`${shot}: the camera is inside something at ${r.buried.slice(0, 5).map(t => `${t.toFixed(1)} s`).join(", ")}${r.buried.length > 5 ? " and on" : ""}`] : []),
        ...(r.late ? [`${shot}: ${r.late} pictures were kept with some of the land still on its way`] : []),
        ...r.uncued.map(c => `${shot}: something over the picture waits on the cue ${JSON.stringify(c)}, never given`),
    ])
}
