import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"
import { err } from "../../errors"

type Env = Record<string, string | undefined>

/**
 * Display — somewhere to draw that isn't the desktop (terra view --render): a sway of its own with no screen,
 * drawn by the GPU, where sway is installed; else Xvfb, drawn on the CPU (slow, the same pictures). Built by
 * `boot`, stopped by `stop`.
 */
export async function bootDisplay(opts: { screen: { w: number; h: number } }) {
    const dir = mkdtempSync(join(tmpdir(), "terra-display-"))
    const sway = Bun.which("sway") ? await startSway(dir, opts.screen) : null
    if (!sway && !Bun.which("xvfb-run")) {
        rmSync(dir, { recursive: true, force: true })
        throw err("DISPLAY_FAILED", { detail: "neither sway nor xvfb-run is installed" })
    }
    return {
        kind: sway ? "gpu" as const : "soft" as const,
        /** The engine's command, run on this display. */
        wrap(command: string[]): string[] {
            return sway ? command : ["xvfb-run", "-a", "-s", `-screen 0 ${opts.screen.w}x${opts.screen.h}x24`, ...command]
        },
        /** The environment with the desktop's display taken away (SDL and Chromium prefer Wayland, and would open there), this one's given. */
        env(e: Env): Env {
            return { ...desktopless(e), ...(sway ? { DISPLAY: sway.display } : {}), XDG_SESSION_TYPE: "x11", SDL_VIDEODRIVER: "x11" }
        },
        stop(): void {
            sway?.process.kill()
            rmSync(dir, { recursive: true, force: true })
        },
    }
}

export type DisplayT = Awaited<ReturnType<typeof bootDisplay>>

function desktopless(e: Env): Env {
    const { WAYLAND_DISPLAY: _w, DISPLAY: _d, HYPRLAND_INSTANCE_SIGNATURE: _h, SWAYSOCK: _s, ...rest } = e
    return rest
}

// a sway with no screen, until it says its Xwayland's display
async function startSway(dir: string, screen: { w: number; h: number }) {
    const said = join(dir, "display")
    const log = join(dir, "sway.log")
    // (no border: what's drawn is the whole screen, to the pixel)
    writeFileSync(join(dir, "sway.conf"), `xwayland force\ndefault_border none\noutput HEADLESS-1 resolution ${screen.w}x${screen.h}\nexec sh -c 'echo "$DISPLAY" > ${said}'\n`)
    const proc = Bun.spawn(["sway", "--unsupported-gpu", "-c", join(dir, "sway.conf")], {
        env: { ...desktopless(process.env), WLR_BACKENDS: "headless", WLR_LIBINPUT_NO_DEVICES: "1" },
        stdout: "ignore", stderr: Bun.file(log),
    })
    const until = Date.now() + 15_000
    while (!existsSync(said) || readFileSync(said, "utf8").trim() === "") {
        if (proc.exitCode !== null || Date.now() > until) {
            proc.kill()
            const tail = existsSync(log) ? readFileSync(log, "utf8").split("\n").slice(-15).join("\n") : ""
            throw err("DISPLAY_FAILED", { detail: `the headless sway didn't start:\n${tail}` })
        }
        await Bun.sleep(100)
    }
    return { process: proc, display: readFileSync(said, "utf8").trim() }
}
