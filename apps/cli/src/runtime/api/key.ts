/**
 * key — what a thing is, as a short name: a hash of its kind and its checked values (another
 * thing's key standing for it), so the same source makes the same key in any process and any
 * change to it another. Art is baked and found by them (art/store.ts), so a picture is named
 * without drawing it.
 */
export function key(kind: string, value: unknown): string {
    return new Bun.CryptoHasher("sha256").update(`${kind}\0${JSON.stringify(value)}`).digest("hex").slice(0, 32)
}
