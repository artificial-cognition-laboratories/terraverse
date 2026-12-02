const HELLO = Buffer.from("TVRELAY?")
const ANSWER = Buffer.from("TVRELAY!")

export type Answer = `port ${number}` | "waiting" | "ready" | "full"

/**
 * The relay's own datagrams; everything else on a session's port is the
 * game's and passes untouched. A hello is `TVRELAY?<token>`, an answer
 * `TVRELAY!<answer> <the token's last 8 characters>`: always shorter, so the
 * relay can't amplify a flood, and a host with several joiners on the way can
 * tell whose answer it is. The game's side is online/relay.cpp.
 */
export const wire = {
    hello: (token: string): Buffer => Buffer.concat([HELLO, Buffer.from(token)]),
    /** The token a hello carries; null when the datagram isn't one. */
    token: (data: Buffer): string | null =>
        data.subarray(0, HELLO.length).equals(HELLO) ? data.subarray(HELLO.length).toString() : null,
    answer: (answer: Answer, token: string): Buffer => Buffer.concat([ANSWER, Buffer.from(`${answer} ${token.slice(-8)}`)]),
}
