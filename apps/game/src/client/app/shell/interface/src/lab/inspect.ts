import { onBeforeUnmount, ref } from "vue"
import type { BridgeHandle, LabPlace, LabProfile, LabReading } from "../bridge/index.ts"

/**
 * Asking the terragen lab's land why (lab/terragen/inspect.h; sprint 180, step 3). `reading`: the land under the
 * mouse, asked for a few times a second while it moves (one read at a time, the newest place wins). A line: while
 * `lining`, a click on the planet sets its start, the next its end, and `profile` is the land along it.
 */
export function Inspect(opts: { bridge: BridgeHandle }) {
    const reading = ref<LabReading | null>(null)
    const profile = ref<LabProfile | null>(null)
    const lining = ref(false)
    const start = ref<LabPlace | null>(null)
    const problem = ref<string | null>(null)
    const fail = (error: unknown) => { problem.value = error instanceof Error ? error.message : String(error) }

    let last: LabPlace | null = null
    let reading_ = false
    const POLL_MS = 200
    const timer = window.setInterval(async () => {
        if (reading_) return
        reading_ = true
        try {
            const place = await opts.bridge.send("lab.pick", {})
            if (place && (!last || Math.abs(place.latitude - last.latitude) + Math.abs(place.longitude - last.longitude) > 1e-9)) {
                last = place
                reading.value = await opts.bridge.send("lab.read", place)
                problem.value = null
            }
        } catch (error) { fail(error) } finally { reading_ = false }
    }, POLL_MS)

    const off = opts.bridge.on((message) => {
        if (!lining.value || message.kind !== "planetarium" || message.event !== "picked") return
        const place = { latitude: message.latitude, longitude: message.longitude }
        if (!start.value) { start.value = place; return }
        const from = start.value
        start.value = null
        lining.value = false
        opts.bridge.send("lab.profile", { from: from, to: place, samples: 400 }).then((p) => { profile.value = p }, fail)
    })
    onBeforeUnmount(() => {
        window.clearInterval(timer)
        off()
        opts.bridge.send("lab.unline", {}).catch(() => undefined)
    })

    function line() { lining.value = true; start.value = null }
    function clear() {
        profile.value = null
        lining.value = false
        start.value = null
        opts.bridge.send("lab.unline", {}).catch(fail)
    }
    return { reading: reading, profile: profile, lining: lining, start: start, problem: problem, line: line, clear: clear }
}

export type InspectHandle = ReturnType<typeof Inspect>
