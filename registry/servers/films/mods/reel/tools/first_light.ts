// assets/music/first_light.ogg, made from nothing but this: `bun tools/first_light.ts [seconds]` (ffmpeg writes the ogg).
import { join } from "node:path"

const RATE = 48000
const LONG = Number(process.argv[2] ?? 60)
const BAR = 5
const TAU = 2 * Math.PI
const N = Math.floor(LONG * RATE)

type Stereo = readonly [Float64Array, Float64Array]
const dry: Stereo = [new Float64Array(N), new Float64Array(N)]

let seed = 7
/** The same numbers every run, so the file's the same. */
function random(from: number, to: number): number {
    seed = (seed * 1664525 + 1013904223) >>> 0
    return from + (to - from) * seed / 2 ** 32
}

const hz = (note: number) => 440 * 2 ** ((note - 69) / 12)

function add(start: number, sound: Float64Array, pan: number, gain: number): void {
    const at = Math.floor(start * RATE)
    const sides = [Math.cos((pan + 1) * Math.PI / 4) * gain, Math.sin((pan + 1) * Math.PI / 4) * gain] as const
    for (let i = 0; i < sound.length && at + i < N; i++) {
        dry[0][at + i]! += sound[i]! * sides[0]
        dry[1][at + i]! += sound[i]! * sides[1]
    }
}

/** Strings: detuned voices, their upper partials opening and closing over the note. */
function pad(note: number, long: number, bright: number): Float64Array {
    const out = new Float64Array(Math.floor(long * RATE))
    const swell = out.map((_, i) => Math.sin(Math.PI * i / out.length) ** 0.8)
    for (const cents of [-7, -2.5, 3, 8]) {
        const f = hz(note) * 2 ** (cents / 1200)
        const [phase, slow] = [random(0, TAU), random(0.15, 0.3)]
        for (let k = 1; k <= 8; k++)
            for (let i = 0; i < out.length; i++) {
                const t = i / RATE
                const wobble = 0.01 * Math.sin(TAU * slow * t + phase)
                out[i]! += Math.sin(TAU * f * k * t + k * (phase + wobble)) * swell[i]! ** (2 + (k - 1) * 0.35) * bright ** (k - 1) / k / 4
            }
    }
    return out
}

/** A soft struck note: a felt piano, near enough. */
function bell(note: number): Float64Array {
    const out = new Float64Array(5 * RATE)
    for (let k = 1; k <= 6; k++)
        for (let i = 0; i < out.length; i++) {
            const t = i / RATE
            out[i]! += Math.sin(TAU * hz(note) * k * (1 + 0.0004 * k * k) * t) * Math.exp(-t * (0.8 + 0.7 * k)) / k ** 1.6 * Math.min(1, t / 0.006)
        }
    return out
}

/** A hall: combs side by side, darkened each time round, then smeared by all-passes; a little different each side. */
function hall(input: Float64Array, spread: number): Float64Array {
    const wet = new Float64Array(N)
    for (const long of [1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116]) {
        const line = new Float64Array(Math.round((long + spread) * 1.7))
        let [at, dark] = [0, 0]
        for (let i = 0; i < N; i++) {
            const heard = line[at]!
            dark = heard * 0.62 + dark * 0.38
            line[at] = input[i]! + dark * 0.88
            at = (at + 1) % line.length
            wet[i]! += heard / 8
        }
    }
    for (const long of [225, 556, 441, 341]) {
        const line = new Float64Array(long + spread)
        let at = 0
        for (let i = 0; i < N; i++) {
            const held = line[at]!
            const x = wet[i]!
            line[at] = x + held * 0.5
            wet[i] = held - x * 0.5
            at = (at + 1) % line.length
        }
    }
    return wet
}

// D major, opening out: each bar's bass and what's held over it, and the tune, a phrase a bar: [note, s into it]
const CHORDS = [[38, [57, 62, 66]], [35, [54, 62, 66]], [43, [59, 62, 67]], [45, [57, 61, 64]], [38, [57, 62, 69]], [42, [57, 61, 66]], [43, [59, 62, 71]], [45, [57, 64, 69]]] as const
const TUNE = [[[74, 0], [69, 1.25], [78, 2.5], [76, 3.75]], [[74, 0], [66, 1.25], [69, 2.5]], [[71, 0], [74, 1.25], [79, 2.5], [78, 3.75]], [[76, 0], [69, 2.5]]] as const

const bars = Math.ceil(LONG / BAR)
for (let b = 0; b < bars; b++) {
    const [bass, notes] = CHORDS[b % CHORDS.length]!
    const grow = Math.min(1, 0.45 + b / Math.max(1, bars - 2) * 0.55)
    const start = Math.max(0, b * BAR - 0.9)
    add(start, pad(bass, BAR + 2.4, 0.42), 0, 0.3 * grow)
    add(start, pad(bass - 12, BAR + 2.4, 0.2), 0, 0.22 * grow)
    notes.forEach((note, i) => add(start + i * 0.12, pad(note, BAR + 2.2, 0.32 + 0.22 * grow), [-0.6, 0.1, 0.6][i]!, 0.13 * grow))
    if (b >= 3) add(start, pad(notes[2] + 12, BAR + 2.2, 0.25), 0.3, 0.06 * grow)
    if (b >= 1) for (const [note, at] of TUNE[b % TUNE.length]!) add(b * BAR + at, bell(note), random(-0.4, 0.4), 0.17 * grow)
}

const mixed = dry.map((d, side) => {
    const wet = hall(d, side * 23)
    return d.map((x, i) => x + wet[i]! * 0.7)
})
const loudest = mixed.reduce((m, s) => s.reduce((a, x) => Math.max(a, Math.abs(x)), m), 0)
const out = new Float32Array(N * 2)
mixed.forEach((s, side) => s.forEach((x, i) => { out[i * 2 + side] = Math.tanh(x / loudest * 1.4) * 0.8 }))

const file = join(import.meta.dir, "../assets/music/first_light.ogg")
const made = Bun.spawnSync(["ffmpeg", "-loglevel", "error", "-y", "-f", "f32le", "-ar", String(RATE), "-ac", "2", "-i", "-", "-c:a", "libvorbis", "-q:a", "6", file], { stdin: new Uint8Array(out.buffer) })
if (made.exitCode !== 0) throw new Error(`ffmpeg: ${made.stderr.toString()}`)
