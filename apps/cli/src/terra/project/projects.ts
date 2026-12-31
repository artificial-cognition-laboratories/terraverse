import { existsSync, mkdirSync, readdirSync, realpathSync, writeFileSync } from "node:fs"
import { dirname, resolve } from "node:path"
import { err } from "../../errors"
import { KINDS, detectKind, type ProjectKind } from "./kinds"
import { freshSystem } from "./create/system"
import { names } from "./names"
import { Project, type ProjectT } from "./project"
import type { ServerT } from "./server"
import type { DigestsT } from "../inputs"
import type { Baker, PrepareInput, PreparedServer } from "./types"

/** A server project: its extension there for the reading, and prepare's result a server's. */
export type ServerProjectT = Omit<ProjectT, "kind" | "server" | "prepare"> & {
    readonly kind: "server"
    readonly server: ServerT
    prepare(e?: PrepareInput): Promise<PreparedServer>
}

/**
 * A folder by its real name: symlinks followed and, on Windows, 8.3 short names (RUNNER~1)
 * made long. bun install resolves file: dependencies against the real name, so a project
 * opened by another name sends it looking somewhere that isn't there. A path that doesn't
 * exist is left as it is, for the caller to refuse.
 */
function real(path: string): string {
    const absolute = resolve(path)
    return existsSync(absolute) ? realpathSync.native(absolute) : absolute
}

/** Projects — finds and opens projects of every kind: which folder, and what kind it is. */
export function Projects(opts: {
    bun: string
    /** A prepared server folder's blocks and items baked by the engine (Engine's bake). */
    baker: Baker
    /** The files everything's prepared from, by content: one for all, since servers share mods. */
    digests: DigestsT
}) {
    const opened = new Map<string, ProjectT>()

    /** The project at `root`. */
    function open(root: string): ProjectT {
        const absolute = real(root)
        const kind = detectKind(absolute)
        if (!kind) throw err("PROJECT_NOT_FOUND", { detail: `${absolute} has no package.json and project config` })
        const existing = opened.get(absolute)
        if (existing) return existing
        const project = Project({ root: absolute, kind: kind, bun: opts.bun, baker: opts.baker, digests: opts.digests })
        opened.set(absolute, project)
        return project
    }

    /** The nearest project at or above `from`. */
    function find(from: string): ProjectT {
        const start = real(from)
        for (let dir = start; ; dir = dirname(dir)) {
            if (detectKind(dir)) return open(dir)
            if (dirname(dir) === dir) throw err("PROJECT_NOT_FOUND", { detail: `nothing at or above ${start}` })
        }
    }

    /** The nearest server at or above `from`, refusing any other kind. */
    function server(from: string): ServerProjectT {
        const project = find(from)
        if (project.kind !== "server" || !project.server)
            throw err("PROJECT_WRONG_KIND", { detail: `${project.root} is a ${project.kind}, not a server (no ${KINDS.server.config})` })
        return {
            ...project,
            kind: "server",
            server: project.server,
            async prepare(e?: PrepareInput): Promise<PreparedServer> {
                const prepared = await project.prepare(e)
                if (prepared.kind !== "server") throw err("PROJECT_WRONG_KIND", { detail: `${project.root} prepared as a ${prepared.kind}` })
                return prepared
            },
        }
    }

    /**
     * A new project of `kind` in `dir`, named `name` (its package name), opened. Refuses a
     * folder that exists and isn't empty: init never writes over anyone's files.
     */
    function create(kind: ProjectKind, e: { dir: string; name: string }): ProjectT {
        const root = resolve(e.dir)
        if (existsSync(root) && readdirSync(root).length > 0)
            throw err("PROJECT_EXISTS", { detail: `${root} isn't empty` })
        const scaffold = KINDS[kind].scaffold({ name: e.name, title: names.title(e.name), system: freshSystem() })
        for (const dir of scaffold.dirs) mkdirSync(`${root}/${dir}`, { recursive: true })
        for (const [path, text] of Object.entries(scaffold.files)) {
            mkdirSync(dirname(`${root}/${path}`), { recursive: true })
            writeFileSync(`${root}/${path}`, text)
        }
        return open(root)
    }

    return { open: open, find: find, server: server, create: create }
}

export type ProjectsT = ReturnType<typeof Projects>

export type { ProjectKind }
