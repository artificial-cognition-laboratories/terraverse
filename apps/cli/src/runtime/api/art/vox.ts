import { err } from "../../../errors"
import type { Voxels } from "./light"

/**
 * vox — a held shape as a MagicaVoxel .vox file (version 150), so a bake opens in any voxel
 * viewer. MagicaVoxel is Z-up and we're Y-up: our (x, y, z) is its (x, z, y). Each colour's
 * substance rides in its material (MATL, `_matter`), which is also how many colours there are.
 * The origin isn't the file's: it stays in the index beside it.
 */
export const vox = {
    encode(v: Voxels): Uint8Array {
        const [sx, sy, sz] = v.size
        const xyzi: number[] = []
        for (let z = 0; z < sz; z++)
            for (let y = 0; y < sy; y++)
                for (let x = 0; x < sx; x++) {
                    const c = v.cells[x + sx * (y + sy * z)]!
                    if (c !== 0) xyzi.push(x, z, y, c)
                }
        const rgba = new Uint8Array(1024)
        v.palette.forEach((rgb, i) => rgba.set([(rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255], i * 4))
        const children = [
            chunk("SIZE", ints(sx, sz, sy)),
            chunk("XYZI", concat(ints(xyzi.length / 4), new Uint8Array(xyzi))),
            chunk("RGBA", rgba),
            ...v.matter.map((m, i) => chunk("MATL", concat(ints(i + 1), dict({ _type: "_diffuse", _matter: m })))),
        ]
        return concat(ascii("VOX "), ints(150), chunk("MAIN", new Uint8Array(0), concat(...children)))
    },

    decode(bytes: Uint8Array, origin: Voxels["origin"], grain: Voxels["grain"] = 16): Voxels {
        const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength)
        if (text(bytes, 0, 4) !== "VOX " || text(bytes, 8, 4) !== "MAIN") throw bad("not a .vox file")
        let size: [number, number, number] | null = null
        let points: Uint8Array | null = null
        let rgba: Uint8Array | null = null
        const matter: string[] = []
        for (let at = 20; at < bytes.length; ) {
            const id = text(bytes, at, 4), n = view.getUint32(at + 4, true), body = at + 12
            if (id === "SIZE") size = [view.getUint32(body, true), view.getUint32(body + 8, true), view.getUint32(body + 4, true)]
            else if (id === "XYZI") points = bytes.subarray(body + 4, body + 4 + view.getUint32(body, true) * 4)
            else if (id === "RGBA") rgba = bytes.subarray(body, body + 1024)
            else if (id === "MATL") {
                const m = readDict(view, bytes, body + 4)._matter
                if (m === undefined) throw bad("a material has no _matter")
                matter[view.getUint32(body, true) - 1] = m
            }
            at = body + n + view.getUint32(at + 8, true)
        }
        if (!size || !points || !rgba) throw bad("it lacks SIZE, XYZI or RGBA")
        const [sx, sy, sz] = size
        const cells = new Array<number>(sx * sy * sz).fill(0)
        for (let i = 0; i < points.length; i += 4) cells[points[i]! + sx * (points[i + 2]! + sy * points[i + 1]!)] = points[i + 3]!
        const palette = matter.map((_, i) => (rgba[i * 4]! << 16) | (rgba[i * 4 + 1]! << 8) | rgba[i * 4 + 2]!)
        return { grain: grain, size: size, palette: palette, matter: matter, origin: origin, cells: cells }
    },
}

function chunk(id: string, content: Uint8Array, children: Uint8Array = new Uint8Array(0)): Uint8Array {
    return concat(ascii(id), ints(content.length, children.length), content, children)
}

function dict(d: Record<string, string>): Uint8Array {
    const parts = [ints(Object.keys(d).length)]
    for (const [k, v] of Object.entries(d)) parts.push(str(k), str(v))
    return concat(...parts)
}

function readDict(view: DataView, bytes: Uint8Array, at: number): Record<string, string> {
    const out: Record<string, string> = {}
    const count = view.getUint32(at, true)
    at += 4
    const next = () => {
        const n = view.getUint32(at, true)
        const s = new TextDecoder().decode(bytes.subarray(at + 4, at + 4 + n))
        at += 4 + n
        return s
    }
    for (let i = 0; i < count; i++) {
        const k = next()
        out[k] = next()
    }
    return out
}

function str(s: string): Uint8Array {
    const b = new TextEncoder().encode(s)
    return concat(ints(b.length), b)
}

function ints(...n: number[]): Uint8Array {
    const out = new Uint8Array(n.length * 4)
    const view = new DataView(out.buffer)
    n.forEach((v, i) => view.setUint32(i * 4, v, true))
    return out
}

function ascii(s: string): Uint8Array {
    return new TextEncoder().encode(s)
}

function text(bytes: Uint8Array, at: number, n: number): string {
    return new TextDecoder().decode(bytes.subarray(at, at + n))
}

function concat(...parts: Uint8Array[]): Uint8Array {
    const out = new Uint8Array(parts.reduce((n, p) => n + p.length, 0))
    let at = 0
    for (const p of parts) {
        out.set(p, at)
        at += p.length
    }
    return out
}

function bad(why: string) {
    return err("ART_NOT_BAKED", { detail: `a baked held shape can't be read: ${why}. Prepare the server again (terra prepare)` })
}
