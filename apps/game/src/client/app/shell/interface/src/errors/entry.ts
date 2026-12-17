// The shape of a catalogue's entry and of an err::Error as JSON (library/platform/error: entry.h, json.cpp).
// The catalogues beside this are generated (bun gen:errors); this file isn't.

export type Source = "player" | "world" | "mod" | "engine" | "network" | "file"
export type Severity = "fatal" | "recovered" | "degraded"

export type Entry = {
    readonly code: string
    /** The headline a person reads. */
    readonly title: string
    /** A sentence or two for someone who's never read the code. */
    readonly description: string
    readonly source: Source
    readonly severity: Severity
    /** The person caused it and can fix it: shown as its headline, never with internals. */
    readonly expected: boolean
}

/** err::Error::json(): what the bridge sends with a failure. Internals only when it isn't expected. */
export type ErrorJson = Entry & {
    key: string
    /** This occurrence, where the title names the kind. Empty when the title says it all. */
    detail: string
    context: Record<string, string>
    where?: { file: string; line: number; function: string }
    cause?: Partial<ErrorJson> & { detail: string }
    frames?: string[]
}
