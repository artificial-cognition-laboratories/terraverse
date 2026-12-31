import { Configs } from "./configs"
import { ConfigEditor } from "./editor"
import { Frame } from "./frame"
import { Install } from "./install"
import { KINDS, type ProjectKind } from "./kinds"
import { Packages } from "./packages"
import { Prepare } from "./prepare"
import { Server } from "./server"
import { Snapshot } from "./snapshot"
import { Typegen } from "./typegen"
import type { Baker } from "./types"
import type { DigestsT } from "../inputs"

type ProjectOpts = {
    root: string
    kind: ProjectKind
    /** The program to run as bun, for installs: terra itself. */
    bun: string
    /** A prepared server folder's blocks and items baked by the engine: a server's last step. */
    baker: Baker
    digests: DigestsT
}

/**
 * Project — one project of any kind on disk. Pure composition: the verbs are owned by
 * the leaves, and every kind gets the same surface. What a kind is lives in KINDS; the
 * one thing beyond it is `server`, the server kind's extension, null for the others.
 */
export function Project(opts: ProjectOpts) {
    const frame = Frame({ root: opts.root })
    const packages = Packages({})
    const configs = Configs({})
    const install = Install({ root: opts.root, bun: opts.bun })
    const typegen = Typegen({ frame: frame })
    const server = KINDS[opts.kind].runs ? Server({ root: opts.root, frame: frame, packages: packages, configs: configs, typegen: typegen, baker: opts.baker, digests: opts.digests, exec: opts.bun }) : null
    const prepare = Prepare({
        root: opts.root,
        kind: opts.kind,
        packages: packages,
        configs: configs,
        install: install,
        typegen: typegen,
        server: server,
    })

    const editor = ConfigEditor({ path: `${opts.root}/${KINDS[opts.kind].config}`, define: KINDS[opts.kind].define })

    return {
        root: opts.root,
        kind: opts.kind,
        frame: frame,
        /** Its config file, changed by machine: a value set or removed, the author's layout kept. */
        config: editor,
        prepare: prepare.run,
        /** Its package.json, read and checked: its name and version. */
        pkg: () => packages.read(`${opts.root}/package.json`),
        /** Some of its files as they are now, to put back. */
        snapshot: (files: readonly string[]) => Snapshot({ root: opts.root, files: files }),
        server: server,
    }
}

export type ProjectT = ReturnType<typeof Project>
