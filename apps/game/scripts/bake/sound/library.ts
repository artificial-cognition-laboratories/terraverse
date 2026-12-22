/**
 * The sound library (planning/sprint-189-sound-lab.md): recorded sounds gathered to listen to in the sound lab, before
 * any is kept. Each is made a mono Ogg Vorbis (OpenAL places only mono) under .output/sound/library/<source>/<pack>/,
 * and recorded in that folder's library.json with where it came from and its licence. Nothing here goes in the store:
 * a sound chosen is cut and levelled into it later.
 *
 *   bun sound:library import <zip or folder>... --source kenney [--licence CC0] [--url <page>]
 *   bun sound:library freesound "<query>" [--count 30] [--pack <name>]    (needs FREESOUND_KEY in the root .env)
 *
 * Freesound: only CC0, and its high-quality previews (an original needs a signed-in download, OAuth2).
 */
import { $ } from "bun"
import { existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, statSync } from "node:fs"
import { basename, extname, join, resolve } from "node:path"
import { tmpdir } from "node:os"

const ROOT = resolve(import.meta.dir, "../../../../..")
const LIBRARY = join(ROOT, ".output/sound/library")
const AUDIO = new Set([".wav", ".ogg", ".mp3", ".flac", ".aif", ".aiff", ".m4a"])

type Entry = { file: string; name: string; source: string; pack: string; licence: string; author: string | null; url: string | null; seconds: number; tags: string[] }

const [command, ...rest] = process.argv.slice(2)
const flag = (name: string, fallback: string | null = null) => {
    const i = rest.indexOf(`--${name}`)
    return i >= 0 && rest[i + 1] ? rest[i + 1] : fallback
}
const loose = rest.filter((a, i) => !a.startsWith("--") && !(i > 0 && rest[i - 1].startsWith("--")))

if (command === "import") await importAll()
else if (command === "freesound") await freesound()
else {
    console.error("bun sound:library import <zip or folder>... --source <name> | freesound \"<query>\" [--count n]")
    process.exit(2)
}

async function importAll() {
    const source = flag("source")
    if (!source || !loose.length) throw new Error("import: give the zips or folders, and --source (kenney, …)")
    for (const given of loose) {
        const path = resolve(given)
        if (!existsSync(path)) throw new Error(`import: ${path} isn't there`)
        const pack = slug(basename(path, extname(path)).replace(/^kenney_/, ""))
        let dir = path
        let unpacked: string | null = null
        if (extname(path) === ".zip") {
            unpacked = mkdtempSync(join(tmpdir(), "terra-sound-"))
            await $`unzip -q -o ${path} -d ${unpacked}`
            dir = unpacked
        }
        const files = walk(dir).filter((f) => AUDIO.has(extname(f).toLowerCase()))
        const entries: Entry[] = []
        for (const f of files) {
            const name = slug(basename(f, extname(f)))
            const out = await convert(f, source, pack, name)
            entries.push({ file: out.file, name: name, source: source, pack: pack, licence: flag("licence", "CC0")!, author: flag("author"),
                url: flag("url"), seconds: out.seconds, tags: [] })
        }
        record(source, pack, entries)
        if (unpacked) rmSync(unpacked, { recursive: true, force: true })
        console.log(`${source}/${pack}: ${entries.length} sounds`)
    }
}

async function freesound() {
    const key = process.env.FREESOUND_KEY ?? envKey("FREESOUND_KEY")
    if (!key) throw new Error("freesound: no FREESOUND_KEY in the root .env (a key from https://freesound.org/apiv2/apply)")
    const query = loose[0]
    if (!query) throw new Error("freesound: give a query (\"wolf howl\")")
    const count = Number(flag("count", "30"))
    const pack = slug(flag("pack", query)!)
    const params = new URLSearchParams({ query: query, filter: 'license:"Creative Commons 0"', page_size: String(Math.min(count, 150)),
        fields: "id,name,username,license,previews,duration,url,tags", token: key })
    const reply = await fetch(`https://freesound.org/apiv2/search/text/?${params}`)
    if (!reply.ok) throw new Error(`freesound: the search said ${reply.status} ${await reply.text()}`)
    const found = (await reply.json()) as { results: { id: number; name: string; username: string; license: string; duration: number; url: string; tags: string[]; previews: Record<string, string> }[] }
    const entries: Entry[] = []
    const work = mkdtempSync(join(tmpdir(), "terra-sound-"))
    for (const r of found.results) {
        const preview = r.previews["preview-hq-ogg"]
        const got = await fetch(preview)
        if (!got.ok) { console.error(`  ${r.id}: the preview said ${got.status}: skipped`); continue }
        const raw = join(work, `${r.id}.ogg`)
        await Bun.write(raw, await got.arrayBuffer())
        const name = `${r.id}-${slug(r.name.replace(/\.[a-z0-9]+$/i, ""))}`.slice(0, 60)
        const out = await convert(raw, "freesound", pack, name)
        entries.push({ file: out.file, name: r.name, source: "freesound", pack: pack, licence: "CC0", author: r.username, url: r.url,
            seconds: out.seconds, tags: r.tags.slice(0, 8) })
    }
    rmSync(work, { recursive: true, force: true })
    record("freesound", pack, entries)
    console.log(`freesound/${pack}: ${entries.length} sounds (${found.results.length} found, CC0 only)`)
}

// mono, 48 kHz, its rumble under 30 Hz out and its peak at -1 dBFS (nothing else changed), so each is heard at a level
// beside the others
async function convert(from: string, source: string, pack: string, name: string) {
    const dir = join(LIBRARY, slug(source), pack)
    mkdirSync(dir, { recursive: true })
    const file = join(dir, `${name}.ogg`)
    const probe = await $`ffmpeg -nostdin -hide_banner -i ${from} -ac 1 -af highpass=f=30,volumedetect -f null -`.quiet().nothrow()
    const peak = Number(/max_volume: (-?[\d.]+) dB/.exec(probe.stderr.toString())?.[1])
    if (!Number.isFinite(peak)) throw new Error(`${from}: ffmpeg can't read it (${probe.stderr.toString().trim().split("\n").pop()})`)
    await $`ffmpeg -nostdin -loglevel error -y -i ${from} -ac 1 -ar 48000 -af highpass=f=30,volume=${-1 - peak}dB -c:a libvorbis -q:a 6 ${file}`.quiet()
    const seconds = Number((await $`ffprobe -v error -show_entries format=duration -of csv=p=0 ${file}`.text()).trim())
    return { file: file, seconds: seconds }
}

function record(source: string, pack: string, entries: Entry[]) {
    const index = join(LIBRARY, slug(source), pack, "library.json")
    Bun.write(index, JSON.stringify({ note: "Gathered by bun sound:library to listen to in the sound lab: not the store.", sounds: entries }, null, 1) + "\n")
}

// a key from the root .env (bun reads only the folder it's run in)
function envKey(name: string) {
    const file = join(ROOT, ".env")
    if (!existsSync(file)) return undefined
    const line = readFileSync(file, "utf8").split("\n").find((l: string) => l.startsWith(`${name}=`))
    return line?.slice(name.length + 1).trim().replace(/^["']|["']$/g, "") || undefined
}

function walk(dir: string): string[] {
    return readdirSync(dir).flatMap((n) => {
        const p = join(dir, n)
        return statSync(p).isDirectory() ? walk(p) : [p]
    })
}

function slug(s: string) {
    return s.toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "") || "sound"
}
