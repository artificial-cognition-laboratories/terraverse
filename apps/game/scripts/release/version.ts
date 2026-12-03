// The version being released: package.json's, as a tag (v0.2.0).
export function releaseTag(): string {
    const pkg: unknown = JSON.parse(require("fs").readFileSync(packageJson, "utf8"))
    const version = typeof pkg === "object" && pkg !== null && "version" in pkg ? pkg.version : undefined
    if (typeof version !== "string" || !/^\d+\.\d+\.\d+(-[0-9A-Za-z.]+)?$/.test(version))
        throw new Error(`release: package.json needs a "version" like 0.2.0 (has ${JSON.stringify(version)})`)
    return `v${version}`
}

/** Runs a command; throws with its output if it fails. */
export async function run(argv: string[]): Promise<string> {
    const proc = Bun.spawn(argv, { stdout: "pipe", stderr: "pipe" })
    const [out, err, code] = await Promise.all([new Response(proc.stdout).text(), new Response(proc.stderr).text(), proc.exited])
    if (code !== 0) throw new Error(`${argv.join(" ")} failed (${code}): ${err.trim() || out.trim()}`)
    return out.trim()
}

export type Build = { databaseId: number; headSha: string; status: string; conclusion: string | null; url: string }

/** The release builds of a version, newest first: release.yml's runs, by the name it gives them. */
export async function builds(tag: string): Promise<Build[]> {
    const runs = JSON.parse(await run(["gh", "run", "list", "--workflow", "release.yml", "--event", "workflow_dispatch",
        "--json", "databaseId,headSha,status,conclusion,url,displayTitle", "--limit", "20"])) as (Build & { displayTitle: string })[]
    return runs.filter(r => r.displayTitle === `release ${tag}`)
}

/** Bumps package.json's patch version (0.2.0 → 0.2.1, dropping any prerelease) and returns the new tag. */
export function bumpPatch(): string {
    const fs = require("fs")
    const [major, minor, patch] = releaseTag().slice(1).split("-")[0].split(".").map(Number)
    const next = `${major}.${minor}.${patch + 1}`
    const text: string = fs.readFileSync(packageJson, "utf8")
    fs.writeFileSync(packageJson, text.replace(/("version"\s*:\s*)"[^"]*"/, `$1"${next}"`))
    return releaseTag()
}

/** The repo root's package.json, which holds the game's version, as an absolute path (scripts run from apps/game). */
export const packageJson = require("path").resolve(import.meta.dir, "../../../../package.json")
