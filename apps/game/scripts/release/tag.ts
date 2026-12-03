// Starts a release: pushes the commit and has .github/workflows/release.yml build and
// publish it as package.json's version. Publishing makes the tag, so a failed build leaves none.
// If that version is already tagged, the patch is bumped and committed first.
import { builds, bumpPatch, packageJson, releaseTag, run } from "./version"

async function taken(tag: string): Promise<boolean> {
    return (await run(["git", "tag", "--list", tag])) !== ""
        || (await run(["git", "ls-remote", "--tags", "origin", `refs/tags/${tag}`])) !== ""
}

let tag = releaseTag()
if (await taken(tag)) {
    const from = tag
    while (await taken(tag)) tag = bumpPatch()
    await run(["git", "commit", "-m", `Release ${tag}`, "--", packageJson])
    console.log(`release: ${from} was taken; bumped to ${tag}`)
}

await run(["git", "push", "origin", "HEAD:master"])
const head = await run(["git", "rev-parse", "HEAD"])
const before = new Set((await builds(tag)).map(b => b.databaseId))
await run(["gh", "workflow", "run", "release.yml", "--ref", "master", "-f", `version=${tag}`, "-f", "publish=true"])

// GitHub lists the run a few seconds after it's asked for
for (let tries = 0; ; tries++) {
    const started = (await builds(tag)).find(b => !before.has(b.databaseId))
    if (started) {
        if (started.headSha !== head) {
            await run(["gh", "run", "cancel", String(started.databaseId)])
            throw new Error(`release: master moved to ${started.headSha} as ${tag} started; cancelled: ${started.url}`)
        }
        console.log(`release: GitHub Actions is building ${tag}: ${started.url}`)
        break
    }
    if (tries >= 30) throw new Error(`release: asked for ${tag}'s build and no run appeared in a minute`)
    await Bun.sleep(2000)
}
