import { describe, expect, test } from "bun:test"
import { Panels } from "../../src/runtime/api/game/panels"
import { Refused } from "../../src/runtime/api/refused"
import { Wants } from "../../src/runtime/api/wants"
import { Channel, type Happening } from "../../src/runtime/channel"
import { Running } from "../../src/runtime/running"
import { Call, MemoryWire } from "../../src/runtime/wire"

function setup() {
    const memory = MemoryWire({ answer: () => null })
    const channel = Channel({ wire: memory.wire })
    const running = Running({ channel: channel })
    const panels = Panels({ channel: channel, running: running, wants: Wants({ channel: channel }), pieces: new Map([["horde:shop", "panel"], ["horde:points", "hud"]]) })
    const toasts: string[] = []
    const within = (fn: () => void) => channel.window(fn)
    const step = (happened: Happening[]) => channel.window(() => panels.step(happened, (player, text) => toasts.push(`${player}: ${text}`)))
    const calls = () => memory.written().filter(f => Array.isArray(f.payload)).map(f => f.payload as unknown[])
    // (listeners run as their mod's work: let it finish)
    const settle = () => new Promise(resolve => setTimeout(resolve, 10))
    return { panels: panels, within: within, step: step, calls: calls, toasts: toasts, settle: settle }
}

const here = () => {}

describe("a mod's panels", () => {
    test("opened with its props, changed, and what it asks for heard", async () => {
        const { panels, within, step, calls, settle } = setup()
        const bought: unknown[] = []
        let shop: ReturnType<typeof panels.open> | undefined
        await within(() => {
            shop = panels.open("@cody", here, "horde:shop", { points: 500 }, { title: "The Store" })
            shop.on("buy", item => { bought.push(item) })
            shop.update({ points: 400 })
        })
        expect(calls()).toContainEqual([Call["ui.panel"], "@cody", "", "1", "horde:shop", "The Store", "{\"points\":500}", "game"])
        expect(calls()).toContainEqual([Call["ui.panel"], "@cody", "", "1", "horde:shop", "The Store", "{\"points\":400}", "game"])
        await step([{ kind: "panelEvent", player: "@cody", mod: "", id: "1", name: "buy", args: "[\"shotgun\"]" }])
        await settle()
        expect(bought).toEqual(["shotgun"])
    })

    test("a listener's Refused is the player's toast", async () => {
        const { panels, within, step, toasts, settle } = setup()
        await within(() => {
            panels.open("@cody", here, "horde:shop", {}).on("buy", () => { throw new Refused("Not enough points") })
        })
        await step([{ kind: "panelEvent", player: "@cody", mod: "", id: "1", name: "buy", args: "[]" }])
        await settle()
        expect(toasts).toEqual(["@cody: Not enough points"])
    })

    test("closed by the player, or its mod, its close heard once; nothing after", async () => {
        const { panels, within, step, calls, settle } = setup()
        const closed: string[] = []
        let mine: ReturnType<typeof panels.open> | undefined
        await within(() => {
            panels.open("@cody", here, "horde:shop", {}).on("close", () => { closed.push("by the player") })
            mine = panels.open("@cody", here, "horde:shop", {})
            mine.on("close", () => { closed.push("by its mod") })
        })
        await step([{ kind: "panelClosed", player: "@cody", mod: "", id: "1" }, { kind: "panelClosed", player: "@cody", mod: "", id: "1" }])
        await within(() => { mine?.close(); mine?.close(); mine?.update({}) })
        await settle()
        expect(closed).toEqual(["by the player", "by its mod"])
        expect(calls().filter(c => c[0] === Call["ui.panel.close"])).toEqual([[Call["ui.panel.close"], "@cody", "", "2"]])
    })

    test("a HUD piece, or a panel no mod has, is refused", async () => {
        const { panels, within } = setup()
        const refused: string[] = []
        await within(() => {
            for (const piece of ["horde:points", "horde:nothing"])
                try { panels.open("@cody", here, piece, {}) } catch (e) { refused.push(String((e as Error).message)) }
        })
        expect(refused[0]).toContain("is a HUD piece")
        expect(refused[1]).toContain("no mod has the panel horde:nothing")
    })
})
