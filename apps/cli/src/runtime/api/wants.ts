import type { ChannelT } from "../channel"
import { Call, type Event } from "../wire"
import type { Disposer } from "./handlers"

type EventCode = (typeof Event)[keyof typeof Event]

/**
 * Wants — which events the engine sends. Most only come while some mod has a handler for them
 * (a block placed, a body hurt), so a server nobody listens to encodes nothing. A noun takes a
 * want when its first handler is added and lets it go with its last. A want taken in a window is
 * told at once, so what happens later in it is heard; one taken while loading, at the first window.
 */
export function Wants(opts: { channel: ChannelT }) {
    const counts = new Map<EventCode, number>()
    const told = new Map<EventCode, boolean>()

    function want(event: EventCode): Disposer {
        counts.set(event, (counts.get(event) ?? 0) + 1)
        if (opts.channel.inWindow()) flush()
        let held = true
        return () => {
            if (!held) return
            held = false
            counts.set(event, (counts.get(event) ?? 1) - 1)
        }
    }

    /** Tell the engine what changed. Inside a window. */
    function flush(): void {
        for (const [event, n] of counts) {
            const on = n > 0
            if ((told.get(event) ?? false) === on) continue
            opts.channel.tell(Call["events.want"], event, on)
            told.set(event, on)
        }
    }

    return { want: want, flush: flush }
}

export type WantsT = ReturnType<typeof Wants>
