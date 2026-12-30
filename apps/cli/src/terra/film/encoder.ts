import { rmSync } from "node:fs"
import { err } from "../../errors"
import type { CutDef } from "../../runtime/api/film/films"

export type Size = { readonly w: number; readonly h: number }

// what a player is told the colours are, so none has to guess
const COLOURS = ["-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv"]

/** Encoder — frames into video, by ffmpeg: each shot into a clip as it's shot, then the clips into the film. */
export function Encoder(opts: { bin: string }) {
    const base = [opts.bin, "-hide_banner", "-loglevel", "error", "-nostdin", "-y"]

    /** A clip made of the frames written to a pipe, made here. `done` resolves once they end; `drop` gives it up. */
    async function clip(o: { pipe: string; out: string; size: Size; fps: number }): Promise<{ done: Promise<void>; drop: () => void }> {
        rmSync(o.pipe, { force: true })
        await ran([Bun.which("mkfifo") ?? "mkfifo", o.pipe], "mkfifo")
        const proc = Bun.spawn([...base, "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", `${o.size.w}x${o.size.h}`, "-r", String(o.fps), "-i", o.pipe,
            "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv444p", "-c:v", "libx264", "-preset", "veryfast", "-crf", "8", ...COLOURS, o.out], { stdout: "ignore", stderr: "pipe" })
        return { done: settled(proc, `encoding ${o.out}`), drop: () => proc.kill("SIGKILL") }
    }

    /** The film: its clips one after another as its cut says, faded at its ends, its music under it. */
    async function cut(o: { clips: readonly { file: string; seconds: number; cut: CutDef }[]; fps: number; fade: { in: number; out: number }; music: string | null; out: string }): Promise<number> {
        // (settb after fps, which sets a timebase of its own: a dissolve refuses two that differ)
        const even = `fps=${o.fps},settb=AVTB`
        const steps = o.clips.map((_, i) => `[${i}:v]${even},setpts=PTS-STARTPTS[c${i}]`)
        let total = o.clips[0]?.seconds ?? 0
        let last = "c0"
        o.clips.slice(1).forEach((c, at) => {
            const i = at + 1
            const d = c.cut.dissolve
            steps.push(d > 0 ? `[${last}][c${i}]xfade=transition=fade:duration=${d}:offset=${(total - d).toFixed(4)}[j${i}]` : `[${last}][c${i}]concat=n=2:v=1:a=0,${even}[j${i}]`)
            total += c.seconds - d
            last = `j${i}`
        })
        const fades = [
            ...(o.fade.in > 0 ? [`fade=t=in:st=0:d=${o.fade.in}`] : []),
            ...(o.fade.out > 0 ? [`fade=t=out:st=${(total - o.fade.out).toFixed(4)}:d=${o.fade.out}`] : []),
            "format=yuv420p",
        ]
        steps.push(`[${last}]${fades.join(",")}[v]`)
        const out = Math.max(o.fade.out, 1)
        if (o.music) steps.push(`[${o.clips.length}:a]atrim=0:${total.toFixed(4)},afade=t=in:d=${Math.max(o.fade.in, 0.05)},afade=t=out:st=${Math.max(0, total - out).toFixed(4)}:d=${out},loudnorm=I=-15:TP=-1.5,aresample=48000[a]`)
        await ran([...base, ...o.clips.flatMap(c => ["-i", c.file]), ...(o.music ? ["-i", o.music] : []), "-filter_complex", steps.join(";"),
            "-map", "[v]", ...(o.music ? ["-map", "[a]", "-c:a", "aac", "-b:a", "256k"] : []),
            "-c:v", "libx264", "-preset", "slow", "-crf", "16", ...COLOURS, "-movflags", "+faststart", o.out], `cutting ${o.out}`)
        return total
    }

    return { clip: clip, cut: cut }
}

/** The encoder this machine has. Throws FILM_FAILED where there's none. */
export function encoder(): ReturnType<typeof Encoder> {
    const bin = Bun.which("ffmpeg")
    if (!bin || process.platform === "win32") throw err("FILM_FAILED", { detail: process.platform === "win32" ? "terra film renders video on Linux and macOS for now" : "ffmpeg isn't installed: it makes the video of the frames" })
    return Encoder({ bin: bin })
}

const ran = (command: string[], what: string) => settled(Bun.spawn(command, { stdout: "ignore", stderr: "pipe" }), what)

async function settled(proc: Bun.Subprocess<"ignore", "ignore", "pipe">, what: string): Promise<void> {
    const [said, code] = await Promise.all([new Response(proc.stderr).text(), proc.exited])
    if (code !== 0) throw err("FILM_FAILED", { detail: `${what} failed (${code}): ${said.trim().split("\n").slice(-6).join("\n")}` })
}
