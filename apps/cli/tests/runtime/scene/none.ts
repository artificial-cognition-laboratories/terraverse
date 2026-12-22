import type { ThingT } from "../../../src/runtime/api/game/scene"

/** A scene's things when it places none: asking for one is the test's mistake. */
export const none = (name: string): ThingT => {
    throw new Error(`the test declares no things, and asked for ${name}`)
}
