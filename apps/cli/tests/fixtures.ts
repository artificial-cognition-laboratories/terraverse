// What tests share: the check's server folder, copied somewhere they can change it.
import { cpSync, mkdirSync, mkdtempSync, realpathSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { Terra } from "../src/terra"

export const SERVER_FIXTURE = `${import.meta.dir}/../../game/tests/checks/mods/fixture`

/** A fresh copy of the check's server, and terra opened with this bun as its own. */
export function serverFixture() {
    // The real path, in the platform's separators: Windows runners' TEMP is an 8.3 short
    // name (RUNNER~1), which bun install resolves file: dependencies against wrongly.
    const root = mkdtempSync(join(realpathSync.native(tmpdir()), "terra-server-"))
    cpSync(SERVER_FIXTURE, root, { recursive: true })
    return { root: root, terra: Terra({ exec: process.execPath, baker: noEngine }) }
}

/** The engine's bake as tests have it, with no engine: an empty index, where the engine writes its own. */
export const noEngine = {
    key: () => "no engine",
    async bake(folder: string): Promise<"baked"> {
        mkdirSync(join(folder, ".terra", "assets"), { recursive: true })
        writeFileSync(join(folder, ".terra", "assets", "assets.json"), JSON.stringify({ version: 1, textures: {} }))
        return "baked"
    },
}
