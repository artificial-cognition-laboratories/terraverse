// What staging keeps is what it would make: staged as it stands, then everything baked again from nothing, and the two
// compared by their bytes. One that differs was kept when something it's made from had changed: that's missing from its
// key (a source from content_bake_DIRS or motion_bake_SRCS in src/CMakeLists.txt, or a folder from engine/baked.ts or
// server/fresh.ts in apps/cli).
//     bun check:stage [--draw]   --draw: the pictures mods draw too (minutes); one that differs was drawn before the drawing
//                                changed without its ART_VERSION (apps/cli/src/runtime/api/art/store.ts)

import { join, resolve } from "node:path"
import { Digests } from "../../../cli/src/terra/inputs"

const root = resolve(import.meta.dir, "../../../..")
/** Where staging puts what it makes; the keys beside it say how, not what. */
const MADE = ["server", "servers", "games/terraverse/motion", "games/terraverse/textures"]
const KEYS = new Set(["prepared.key", "bake.key", "stage.key"])

async function staged(...flags: string[]): Promise<Map<string, string>> {
    const code = await Bun.spawn(["bash", join(root, "apps/game/scripts/stage-runtime.sh"), ...flags], { stdio: ["ignore", "inherit", "inherit"] }).exited
    if (code !== 0) throw new Error(`staging ${flags.join(" ")} exited ${code}`)
    const digests = Digests({})
    return new Map(MADE.flatMap(dir => digests.tree(join(root, ".output", dir), KEYS).map(([path, digest]) => [`${dir}/${path}`, digest] as const)))
}

const kept = await staged()
const made = await staged(process.argv.includes("--draw") ? "--draw" : "--fresh")
const stale = [...new Set([...kept.keys(), ...made.keys()])].filter(path => kept.get(path) !== made.get(path)).sort()
if (stale.length > 0) {
    console.error(`check:stage: ${stale.length} of ${made.size} files staging kept aren't what it makes now:`)
    for (const path of stale.slice(0, 20)) console.error(`  ${path}${kept.has(path) ? made.has(path) ? "" : " (no longer made)" : " (missing)"}`)
    process.exit(1)
}
console.log(`check:stage: ok, ${made.size} files the same baked from nothing`)
process.exit(0)
