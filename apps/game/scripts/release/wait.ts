// Waits until the release's builds are attached on GitHub, or a job it needs
// fails. Safe to run again: if it gives up while CI is still building, run
// `bun run release:wait` to keep waiting.
import { builds, releaseTag, run } from "./version"

const tag = releaseTag()
// Every platform release.yml builds: the release is out only when all are attached.
const PLATFORMS = ["linux-x86_64", "windows-x86_64"]
// The jobs a release needs (macOS is built, not published).
const NEEDED = [...PLATFORMS.map(p => p.split("-")[0]), "mods", "publish"]
const ASSETS = [...PLATFORMS.map(p => `terraverse-${tag}-${p}.tar.zst`), "manifest.json", "manifest.json.sig"]
const BUDGET_MS = 28 * 60_000 // under arc's 30-minute step limit
const LOOK_MS = 30_000

const started = Date.now()
for (;;) {
    const latest = (await builds(tag))[0]
    if (latest) {
        // the first of them to fail ends it: the others' builds can't make a release of it
        const { jobs } = JSON.parse(await run(["gh", "run", "view", String(latest.databaseId), "--json", "jobs"])) as
            { jobs: { name: string; status: string; conclusion: string | null }[] }
        const failed = jobs.find(j => NEEDED.includes(j.name) && j.status === "completed" && j.conclusion !== "success")
        if (failed) throw new Error(`release: ${tag}'s ${failed.name} job ended ${failed.conclusion}: ${latest.url}`)
    }

    const release = await run(["gh", "release", "view", tag, "--json", "assets,url"]).catch(() => null)
    if (release) {
        const { assets, url } = JSON.parse(release) as { assets: { name: string }[]; url: string }
        const missing = ASSETS.filter(name => !assets.some(asset => asset.name === name))
        if (missing.length === 0) {
            console.log(`release: ${tag} is out: ${url}`)
            process.exit(0)
        }
    }
    if (Date.now() - started > BUDGET_MS)
        throw new Error(`release: ${tag} is still building${latest ? ` (${latest.url})` : ""}; run \`bun run release:wait\` to keep waiting`)
    console.log(`release: waiting for ${tag}${latest ? ` (${latest.status})` : ""}…`)
    await Bun.sleep(LOOK_MS)
}
