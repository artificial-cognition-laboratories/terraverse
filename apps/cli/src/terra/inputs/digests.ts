import { existsSync, readdirSync, readFileSync, statSync } from "node:fs"
import { join } from "node:path"

/** How long since a file changed before its times tell it apart from its next change: well over a clock tick. */
const SETTLED_MS = 100

type Known = { readonly size: number; readonly mtimeNs: bigint; readonly ctimeNs: bigint; readonly digest: string }

/**
 * Digests — files by what's in them. Each is read once and its digest kept until its size or times
 * change, as git's index does: the servers prepared one after another run many of the same mods, and
 * `terra dev` asks on every save. One written only just now isn't kept: a second save in the same tick
 * of the file system's clock, of the same size, would look like the first.
 */
export function Digests(_opts: Record<string, never>) {
    const known = new Map<string, Known>()

    /** A file's digest; a missing one says it's missing, which is a state too. */
    function file(path: string): string {
        const stat = statSync(path, { bigint: true, throwIfNoEntry: false })
        if (!stat) return "missing"
        const was = known.get(path)
        const size = Number(stat.size)
        if (was && was.size === size && was.mtimeNs === stat.mtimeNs && was.ctimeNs === stat.ctimeNs) return was.digest
        const asked = Date.now()
        const digest = new Bun.CryptoHasher("sha256").update(readFileSync(path)).digest("hex")
        if (asked - Number(stat.ctimeNs / 1_000_000n) > SETTLED_MS) known.set(path, { size: size, mtimeNs: stat.mtimeNs, ctimeNs: stat.ctimeNs, digest: digest })
        return digest
    }

    /** Every file under `root` as [its path in it, its digest], in a fixed order. `except` leaves out a name at any depth, or as `/name` only at the top. */
    function tree(root: string, except: ReadonlySet<string>): (readonly [string, string])[] {
        if (!existsSync(root)) return [["", "missing"]]
        const found: (readonly [string, string])[] = []
        const walk = (dir: string, rel: string): void => {
            // (as bytes order them: the same on every machine)
            for (const name of readdirSync(dir).sort()) {
                if (except.has(name) || (rel === "" && except.has(`/${name}`))) continue
                const path = join(dir, name)
                // (a link to nothing has no stat: it's missing, not a failure)
                if (statSync(path, { throwIfNoEntry: false })?.isDirectory()) walk(path, `${rel}${name}/`)
                else found.push([`${rel}${name}`, file(path)])
            }
        }
        walk(root, "")
        return found
    }

    return { file: file, tree: tree }
}

export type DigestsT = ReturnType<typeof Digests>

/** Key — one digest over named parts, each told apart from its neighbours. */
export function Key(opts: { digests: DigestsT }) {
    const hash = new Bun.CryptoHasher("sha256")

    function value(name: string, text: string | Uint8Array): void {
        hash.update(`${JSON.stringify(name)} ${text.length}\n`)
        hash.update(text)
        hash.update("\n")
    }

    function file(name: string, path: string): void {
        value(name, opts.digests.file(path))
    }

    function tree(name: string, root: string, except: ReadonlySet<string> = NONE): void {
        value(name, JSON.stringify(opts.digests.tree(root, except)))
    }

    return { value: value, file: file, tree: tree, end: () => hash.digest("hex") }
}

export type KeyT = ReturnType<typeof Key>

const NONE: ReadonlySet<string> = new Set()
