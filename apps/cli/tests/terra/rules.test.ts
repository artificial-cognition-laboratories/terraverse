import { describe, expect, test } from "bun:test"
import { isRules } from "../../src/terra/project/server/config"

// what server.config.ts may say, and what the manifest carries to the engine: the same check both ends
describe("a server's rules", () => {
    test("switches and an hour", () => {
        expect(isRules({})).toBe(true)
        expect(isRules({ damage: true, creative: false, hour: 18.5 })).toBe(true)
    })
    test("refused: an hour past the day, a switch that isn't one, a rule nobody knows", () => {
        expect(isRules({ hour: 24 })).toBe(false)
        expect(isRules({ hour: -1 })).toBe(false)
        expect(isRules({ damage: "yes" })).toBe(false)
        expect(isRules({ gravity: true })).toBe(false)
    })
})
