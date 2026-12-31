// What staging makes rather than copies (stage-runtime.sh runs it once the resources are mirrored): the engine's own
// bakes, then every server the game ships, prepared. Each is kept with a key of what it was made from, and made again
// only when that changes. `--fresh` makes everything again, but the pictures mods draw, kept by what they're drawn from
// (.terra/art); `--draw`, those too (minutes).

import { resolve } from "node:path"
import { errOf } from "../../../cli/src/errors"
import { Digests } from "../../../cli/src/terra/inputs"
import { Bakes } from "./bakes"
import { Servers } from "./servers"

const root = resolve(import.meta.dir, "../../../..")
const draw = process.argv.includes("--draw")
const fresh = draw || process.argv.includes("--fresh")

try {
    await Bakes({ root: root, digests: Digests({}), fresh: fresh }).run()
    await Servers({ root: root, fresh: fresh, draw: draw }).run()
} catch (thrown) {
    const error = errOf(thrown)
    console.error(`stage: ${error.code}: ${error.message}`)
    process.exit(1)
}
// (a mod's own timers or handles, left by loading it, never hold staging open)
process.exit(0)
