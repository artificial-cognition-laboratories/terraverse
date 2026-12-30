import { existsSync, readdirSync, realpathSync, rmSync } from "node:fs"
import { join, relative } from "node:path"
import { parse as babel } from "@babel/parser"
import type { BunPlugin } from "bun"
// its self-contained build: the node one requires every template engine consolidate knows, which a
// compiled terra can't carry
import { compileScript, compileStyle, compileTemplate, parse, rewriteDefault } from "@vue/compiler-sfc/dist/compiler-sfc.esm-browser.js"
import { err } from "../../../../errors"
import type { Mod, ViewPiece } from "../../types"

/**
 * What the game serves every mod's frame, never bundled into a mod's own: each read from the global
 * the frame's runtime sets before it loads the bundle (interface/src/view/frame.ts).
 */
export const VIEW_GLOBALS: Readonly<Record<string, string>> = { "vue": "__terraVue", "@terraverse/view": "__terraView" }

/** One mod's view bundle, as built: its files are beside its server half. */
export type ViewBuilt = { readonly css: boolean; readonly hash: string; readonly pieces: readonly ViewPiece[] }

/**
 * View — bundles a mod's view/ (sprint 187): every piece in it, `view/<name>.vue` a panel and
 * `view/hud/<name>.vue` a HUD piece, `view/film/<name>.vue` one over a film's picture, into one view.js (and view.css) for the mod's frame. Vue and the
 * kit stay out, served once by the game; any other .vue file is a part the pieces import.
 */
export function View(opts: { out: (mod: Mod) => string }) {
    async function run(mod: Mod): Promise<ViewBuilt | null> {
        const dir = `${mod.root}/view`
        if (!existsSync(dir)) return null
        const pieces = found(mod, dir)
        if (pieces.length === 0) return null
        const out = opts.out(mod)
        // the bundle's door: each piece by its name, as the frame's runtime mounts them
        const entry = `${out}/view.entry.ts`
        await Bun.write(entry, [
            ...pieces.map((p, i) => `import p${i} from ${JSON.stringify(p.file)}`),
            `export const pieces = {`,
            ...pieces.map((p, i) => `    ${JSON.stringify(p.name)}: { kind: ${JSON.stringify(p.kind)}, component: p${i} },`),
            `}`,
        ].join("\n") + "\n")
        const styles: Style[] = []
        try {
            const result = await Bun.build({
                entrypoints: [entry],
                target: "browser",
                format: "esm",
                minify: true,
                outdir: out,
                naming: "view.js",
                plugins: [sfc(mod, styles)],
            }).catch((e: unknown) => {
                const said = e instanceof AggregateError ? e.errors.map(String).join("\n") : String(e)
                throw err("BUILD_FAILED", { detail: `${mod.name} view/: ${said}`, context: { mod: mod.name } })
            })
            if (!result.success)
                throw err("BUILD_FAILED", { detail: `${mod.name} view/: ${result.logs.map(String).join("\n")}`, context: { mod: mod.name } })
        } finally {
            rmSync(entry, { force: true })
        }
        // always there, if empty: what a frame asks for is the same for every mod
        // by file, not the order the bundler loaded them in (in parallel): the same view, the same bytes
        const css = styles.toSorted((a, b) => a.file < b.file ? -1 : a.file > b.file ? 1 : a.at - b.at).map(s => s.code).join("\n")
        await Bun.write(`${out}/view.css`, css)
        const hasher = new Bun.CryptoHasher("sha256")
        hasher.update(await Bun.file(`${out}/view.js`).arrayBuffer())
        hasher.update(css)
        return { css: css.length > 0, hash: hasher.digest("hex").slice(0, 16), pieces: pieces.map(p => ({ name: p.name, kind: p.kind })) }
    }

    /**
     * Its pieces' types, for its own server half (`declare global`): each HUD piece's props (`ModPieces`), each
     * panel's props and events (`ModPanels`), from its `defineProps` and `defineEmits` type arguments. Types
     * the piece declares itself come along; one imported from another file reads as unknown.
     */
    async function types(mod: Mod): Promise<string> {
        const dir = `${mod.root}/view`
        if (!existsSync(dir)) return ""
        const pieces: string[] = []
        const hud: string[] = []
        const films: string[] = []
        const panels: string[] = []
        for (const p of found(mod, dir)) {
            const space = `TerraView_${p.name.replace(/[^a-z0-9_]/g, "_")}`
            const declared = declaredIn(await Bun.file(p.file).text(), p.file)
            pieces.push(`    namespace ${space} {\n${declared.types.map(t => `        ${t}`).join("\n")}\n        type Props = ${declared.props}\n        type Events = ${declared.events}\n    }`)
            if (p.kind === "hud") hud.push(`        ${JSON.stringify(p.name)}: ${space}.Props`)
            else if (p.kind === "film") films.push(`        ${JSON.stringify(p.name)}: ${space}.Props`)
            else panels.push(`        ${JSON.stringify(p.name)}: { props: ${space}.Props; events: ${space}.Events }`)
        }
        return `// Generated by terra prepare from view/'s pieces. Don't edit.\nexport {}\n\ndeclare global {\n${pieces.join("\n")}\n    interface ModPieces {\n${hud.join("\n")}\n    }\n    interface ModFilmPieces {\n${films.join("\n")}\n    }\n    interface ModPanels {\n${panels.join("\n")}\n    }\n}\n`
    }

    return { run: run, types: types }
}

export type ViewT = ReturnType<typeof View>

type Found = ViewPiece & { readonly file: string }

/** The pieces in view/: its own .vue files panels, hud/'s HUD pieces, film/'s a film's, in name order. */
function found(mod: Mod, dir: string): Found[] {
    const at = (sub: string, kind: ViewPiece["kind"]): Found[] => {
        const folder = sub ? `${dir}/${sub}` : dir
        if (!existsSync(folder)) return []
        return readdirSync(folder)
            .filter(f => f.endsWith(".vue"))
            .sort()
            .map(f => {
                const name = f.slice(0, -4)
                if (!/^[a-z][a-z0-9_]*$/.test(name))
                    throw err("BUILD_FAILED", { detail: `${mod.name}: view/${sub ? `${sub}/` : ""}${f}: a piece's name is lower case, digits and _`, context: { mod: mod.name } })
                return { name: `${mod.prefix}:${name}`, kind: kind, file: `${folder}/${f}` }
            })
    }
    const pieces = [...at("", "panel"), ...at("hud", "hud"), ...at("film", "film")]
    const names = new Set<string>()
    for (const p of pieces) {
        if (names.has(p.name)) throw err("BUILD_FAILED", { detail: `${mod.name}: ${p.name} is two pieces: a name is one of view/, view/hud/ and view/film/'s`, context: { mod: mod.name } })
        names.add(p.name)
    }
    return pieces
}

/** What a piece's script declares: its own types, and its props' and events' type arguments (as source). */
function declaredIn(source: string, file: string): { types: string[]; props: string; events: string } {
    const script = parse(source, { filename: file }).descriptor.scriptSetup?.content ?? ""
    const out = { types: [] as string[], props: "{}", events: "{}" }
    if (!script) return out
    const ast = babel(script, { sourceType: "module", plugins: ["typescript"], errorRecovery: true })
    const text = (n: { start?: number | null; end?: number | null }) => script.slice(n.start ?? 0, n.end ?? 0)
    const visit = (node: unknown): void => {
        if (typeof node !== "object" || node === null) return
        const type: unknown = Reflect.get(node, "type")
        if (type === "CallExpression") {
            const callee: unknown = Reflect.get(node, "callee")
            const name = typeof callee === "object" && callee !== null ? Reflect.get(callee, "name") : undefined
            // (Babel 8 names them typeArguments; 7, typeParameters)
            const params: unknown = Reflect.get(Reflect.get(node, "typeArguments") ?? Reflect.get(node, "typeParameters") ?? {}, "params")
            const first: unknown = Array.isArray(params) ? params[0] : undefined
            if (typeof first === "object" && first !== null && (name === "defineProps" || name === "defineEmits"))
                out[name === "defineProps" ? "props" : "events"] = text(first)
        }
        for (const value of Object.values(node)) {
            if (Array.isArray(value)) value.forEach(visit)
            else if (typeof value === "object" && value !== null && Reflect.has(value, "type")) visit(value)
        }
    }
    for (const statement of ast.program.body) {
        const own = statement.type === "ExportNamedDeclaration" && statement.declaration ? statement.declaration : statement
        if (own.type === "TSTypeAliasDeclaration" || own.type === "TSInterfaceDeclaration") out.types.push(text(own))
        else visit(statement)
    }
    return out
}

/** A .vue file's style, compiled: which file, which of its styles. */
type Style = { file: string; at: number; code: string }

/** .vue files compiled as they're bundled; their styles gathered into `styles`, scoped to each. */
function sfc(mod: Mod, styles: Style[]): BunPlugin {
    return {
        name: "terra-view-sfc",
        setup(build) {
            // Vue and the kit: the frame's, as a CommonJS module, so a named import is a read of it
            build.onResolve({ filter: /^(vue|@terraverse\/view)$/ }, args => ({ path: args.path, namespace: "terra-view-global" }))
            build.onLoad({ filter: /.*/, namespace: "terra-view-global" }, args => ({
                contents: `module.exports = globalThis.${VIEW_GLOBALS[args.path]}`,
                loader: "js",
            }))
            // a piece shows what it's sent: it never reaches the server half. The bundler gives each
            // importer by its real path, so the root is resolved too (macOS's /var is /private/var)
            const server = existsSync(`${mod.root}/server`) ? realpathSync(`${mod.root}/server`) : `${mod.root}/server`
            build.onResolve({ filter: /.*/ }, args => {
                if (!args.importer || !args.path.startsWith(".")) return undefined
                const target = join(args.importer, "..", args.path)
                if (!relative(server, target).startsWith(".."))
                    throw err("BUILD_FAILED", { detail: `${mod.name}: ${relative(mod.root, args.importer)} imports from server/: a piece only shows what it's sent`, context: { mod: mod.name } })
                return undefined
            })
            build.onLoad({ filter: /\.vue$/ }, async args => {
                const source = await Bun.file(args.path).text()
                const file = relative(mod.root, args.path)
                const { descriptor, errors } = parse(source, { filename: args.path })
                if (errors.length > 0) throw failed(mod, file, errors[0])
                const id = new Bun.CryptoHasher("sha256").update(`${mod.name}/${file}`).digest("hex").slice(0, 8)
                const scoped = descriptor.styles.some(s => s.scoped)
                let code: string
                if (descriptor.script || descriptor.scriptSetup) {
                    const script = compileScript(descriptor, {
                        id: id,
                        inlineTemplate: true,
                        templateOptions: { scoped: scoped, compilerOptions: { scopeId: scoped ? `data-v-${id}` : undefined } },
                    })
                    code = rewriteDefault(script.content, "_sfc_main", ["typescript"])
                } else {
                    const template = compileTemplate({
                        source: descriptor.template?.content ?? "",
                        filename: args.path,
                        id: id,
                        scoped: scoped,
                        compilerOptions: { scopeId: scoped ? `data-v-${id}` : undefined },
                    })
                    if (template.errors.length > 0) throw failed(mod, file, template.errors[0])
                    code = `${template.code}\nconst _sfc_main = { render: render }`
                }
                if (scoped) code += `\n_sfc_main.__scopeId = "data-v-${id}"`
                code += `\n_sfc_main.__name = ${JSON.stringify(file)}\nexport default _sfc_main\n`
                for (const [at, style] of descriptor.styles.entries()) {
                    const css = compileStyle({ source: style.content, filename: args.path, id: `data-v-${id}`, scoped: style.scoped })
                    if (css.errors.length > 0) throw failed(mod, file, css.errors[0])
                    styles.push({ file: file, at: at, code: css.code })
                }
                return { contents: code, loader: "ts" }
            })
        },
    }
}

/** A compiler's complaint as `file:line message`, where it has a place. */
function failed(mod: Mod, file: string, e: unknown) {
    const line: unknown = typeof e === "object" && e !== null ? Reflect.get(Reflect.get(e, "loc") ?? {}, "start") : undefined
    const at = typeof line === "object" && line !== null ? `:${Reflect.get(line, "line")}` : ""
    return err("BUILD_FAILED", { detail: `${mod.name}: ${file}${at} ${String(e)}`, context: { mod: mod.name } })
}
