import type { RendererHandle } from "@arcforge/arcline"
import { Terra, type TerraOpts } from "../terra"
import { oldPlaces } from "../terra/home"
import { parseArgs } from "./args"
import { Boundary } from "./boundary"
import { Commands } from "./commands"
import { Presentation } from "./presentation"
import pkg from "../../package.json"

type CliOpts = {
    /** Where terra is: process.execPath. The engine is beside it, and it is bun. */
    exec: string
    /** The folder the engine is in, when it isn't beside exec: a build tree, for terral. */
    engine?: string
    /** The name it was typed as: what the commands it suggests start with. */
    as: string
    /** Where output goes. A test passes arcline's Renderer.capture(). */
    renderer?: RendererHandle
    /** How a prepared server's assets are baked, when not by the engine: tests, which have none. */
    baker?: TerraOpts["baker"]
}

/**
 * Cli — the terra command. Presentation only: arguments in, output and an exit code out.
 * The work is Terra's, and the sidecar is Runtime's.
 */
export function Cli(opts: CliOpts) {
    const terra = Terra({ exec: opts.exec, ...(opts.engine ? { engine: opts.engine } : {}), ...(opts.baker ? { baker: opts.baker } : {}) })
    const presentation = Presentation({ ...(opts.renderer ? { capture: opts.renderer } : {}), registry: terra.registry.where })
    const boundary = Boundary({ presentation: presentation })
    const commands = Commands({ terra: terra, presentation: presentation, version: pkg.version, as: opts.as })

    /** Run argv: the exit code. */
    function dispatch(argv: readonly string[]): Promise<number> {
        return boundary.run(() => {
            // what an older terra kept elsewhere, into the home: once, then nothing to move
            if (!process.env.TERRAVERSE_HOME) terra.home.moveIn(oldPlaces(process.env, process.platform))
            const args = parseArgs(argv)
            presentation.mode.configure(args)
            return commands.find(args)(args)
        })
    }

    return {
        dispatch: dispatch,
        terra: terra,
    }
}

export type CliT = ReturnType<typeof Cli>
