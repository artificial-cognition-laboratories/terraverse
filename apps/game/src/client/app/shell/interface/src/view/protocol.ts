/**
 * What crosses between the page and a mod's frame (sprint 187), by postMessage: props in, and out what the
 * piece asks for, its size, and its failures. Each side checks what arrives against these, the seam.
 */

/** The page → a frame. */
export type ToFrame = { type: "props"; props: Record<string, unknown> }

/** A frame → the page. */
export type FromFrame =
    | { type: "ready" }
    | { type: "size"; width: number; height: number }
    | { type: "event"; name: string; args: unknown[] }
    | { type: "error"; message: string }

const isRecord = (v: unknown): v is Record<string, unknown> => typeof v === "object" && v !== null && !Array.isArray(v)

export const protocol = {
    /** What a frame sent, or null for anything that isn't one of its messages. */
    fromFrame(data: unknown): FromFrame | null {
        if (!isRecord(data)) return null
        switch (data.type) {
            case "ready": return { type: "ready" }
            case "size": return typeof data.width === "number" && typeof data.height === "number" ? { type: "size", width: data.width, height: data.height } : null
            case "event": return typeof data.name === "string" && Array.isArray(data.args) ? { type: "event", name: data.name, args: data.args } : null
            case "error": return typeof data.message === "string" ? { type: "error", message: data.message } : null
            default: return null
        }
    },

    /** What the page sent, or null. */
    toFrame(data: unknown): ToFrame | null {
        if (!isRecord(data) || data.type !== "props" || !isRecord(data.props)) return null
        return { type: "props", props: data.props }
    },

    /** Where a piece is: its frame's address, from the page (`frame.html#horde/horde:points`). */
    address(piece: string): string {
        const [prefix] = piece.split(":")
        return `frame.html#${encodeURIComponent(prefix ?? "")}/${encodeURIComponent(piece)}`
    },
}
