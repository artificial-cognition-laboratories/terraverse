import { createHmac, timingSafeEqual } from "node:crypto"

export type Role = "host" | "joiner"
/** `expires` (ms) is the last moment it can open a session; one already open outlives it. */
export type Claim = { session: string; role: Role; expires: number }

/**
 * Tokens — what ArcLabs signs and the relay checks, with a secret only they
 * share: `base64url(claim JSON).base64url(HMAC-SHA256 of the first part)`.
 * The relay needs no database and never calls ArcLabs.
 */
export function Tokens(opts: { secret: string }) {
    if (opts.secret.length < 32) throw new Error("relay: the secret must be at least 32 characters")
    const mac = (body: string) => createHmac("sha256", opts.secret).update(body).digest()

    function sign(claim: Claim): string {
        const body = Buffer.from(JSON.stringify(claim)).toString("base64url")
        return `${body}.${mac(body).toString("base64url")}`
    }

    /** The claim, or null for anything ArcLabs didn't sign: the internet sends all sorts. */
    function read(token: string): Claim | null {
        const [body, signature, ...rest] = token.split(".")
        if (!body || !signature || rest.length > 0) return null
        const given = Buffer.from(signature, "base64url")
        const wanted = mac(body)
        if (given.length !== wanted.length || !timingSafeEqual(given, wanted)) return null
        // Signed, so ArcLabs wrote it: a bad shape from here is a bug there, and throws.
        const claim = JSON.parse(Buffer.from(body, "base64url").toString()) as Record<string, unknown>
        const { session, role, expires } = claim
        if (typeof session !== "string" || (role !== "host" && role !== "joiner") || typeof expires !== "number") {
            throw new Error("relay: a signed token carries a malformed claim")
        }
        return { session: session, role: role, expires: expires }
    }

    return { sign: sign, read: read }
}
export type Tokens = ReturnType<typeof Tokens>
