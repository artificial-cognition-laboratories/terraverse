// Where a boot run draws: never the desktop's display. `gpu` is a sway of its own with no
// screen (wlroots' headless backend), its Xwayland drawn by the machine's GPU, so frames
// cost what they cost a player; `soft` is Xvfb, drawn on the CPU (llvmpipe): ten frames a
// second, and everything paced by the frame (the far view's installs, the meshes taken)
// waits on that. GPU=soft picks Xvfb; gpu is the default where sway is installed.
import { cpSync, existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs"
import { tmpdir } from "node:os"
import { join } from "node:path"

export type DisplayKind = "gpu" | "soft"

export async function Display(opts: { kind: DisplayKind, screen: { w: number, h: number } }) {
    const dir = mkdtempSync(join(tmpdir(), "boot-display-"))
    const sway = opts.kind === "gpu" ? await startSway(dir, opts.screen) : null

    /** The engine's command, run on this display */
    function command(args: string[]): string[] {
        if (sway) return args
        return ["xvfb-run", "-a", "-s", `-screen 0 ${opts.screen.w}x${opts.screen.h}x24`, ...args]
    }

    /**
     * The environment with the desktop's display taken away (SDL and Chromium both prefer
     * Wayland when they see it, and would open on the desktop), and this one's given
     */
    function env(e: Record<string, string | undefined>): Record<string, string | undefined> {
        const { WAYLAND_DISPLAY: _w, DISPLAY: _d, HYPRLAND_INSTANCE_SIGNATURE: _h, SWAYSOCK: _s, ...rest } = e
        return { ...rest, ...(sway ? { DISPLAY: sway.display } : {}), XDG_SESSION_TYPE: "x11", SDL_VIDEODRIVER: "x11" }
    }

    function stop(): void {
        // (sway's log kept beside the runs': a display that died mid-run says why there)
        if (sway && existsSync(join(dir, "sway.log"))) cpSync(join(dir, "sway.log"), join(import.meta.dir, "../../../../../.output/perf/sway.log"))
        sway?.process.kill()
        rmSync(dir, { recursive: true, force: true })
    }

    return { kind: opts.kind, command: command, env: env, stop: stop }
}

export type DisplayT = Awaited<ReturnType<typeof Display>>

/** gpu where sway is installed, else soft; GPU=soft|gpu chooses */
export function displayKind(given: string | undefined): DisplayKind {
    if (given === "soft" || given === "gpu") return given
    if (given !== undefined) throw new Error(`GPU is gpu or soft, not "${given}"`)
    return Bun.which("sway") ? "gpu" : "soft"
}

/** A sway with no screen, until it says its Xwayland's display */
async function startSway(dir: string, screen: { w: number, h: number }) {
    if (!Bun.which("sway")) throw new Error("GPU=gpu needs sway (a headless compositor drawn by the GPU); GPU=soft uses Xvfb")
    const said = join(dir, "display")
    const conf = join(dir, "sway.conf")
    writeFileSync(conf, `xwayland force\noutput HEADLESS-1 resolution ${screen.w}x${screen.h}\nexec sh -c 'echo "$DISPLAY" > ${said}'\n`)
    const { WAYLAND_DISPLAY: _w, DISPLAY: _d, HYPRLAND_INSTANCE_SIGNATURE: _h, SWAYSOCK: _s, ...rest } = process.env
    const process_ = Bun.spawn(["sway", "--unsupported-gpu", "-c", conf], {
        env: { ...rest, WLR_BACKENDS: "headless", WLR_LIBINPUT_NO_DEVICES: "1" },
        stdout: "ignore", stderr: Bun.file(join(dir, "sway.log")),
    })
    const until = Date.now() + 15_000
    while (!existsSync(said) || readFileSync(said, "utf8").trim() === "") {
        if (process_.exitCode !== null || Date.now() > until) {
            process_.kill()
            const log = existsSync(join(dir, "sway.log")) ? readFileSync(join(dir, "sway.log"), "utf8") : ""
            throw new Error(`the headless sway didn't start (GPU=soft uses Xvfb):\n${log.split("\n").slice(-15).join("\n")}`)
        }
        await Bun.sleep(100)
    }
    return { process: process_, display: readFileSync(said, "utf8").trim() }
}
