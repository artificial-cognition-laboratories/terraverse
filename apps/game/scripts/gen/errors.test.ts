// The errors generator refuses what isn't a catalogue: bun test scripts/gen (bun check runs it)
import { describe, expect, test } from "bun:test"
import { checkAll, header, read } from "./errors"

const entry = { code: "TERRA-TEST-001", title: "A title", description: "A description.", source: "player", severity: "fatal", expected: true }

describe("errors.json", () => {
    test("a catalogue reads, and its header names each entry in PascalCase", () => {
        const c = read("t.json", { namespace: "test", NO_SEED: entry })
        expect(c.area).toBe("TEST")
        expect(header(c)).toContain("inline constexpr ::err::Entry NoSeed = { \"NO_SEED\", \"TERRA-TEST-001\",")
        expect(header(c)).toContain("namespace test::errors {")
    })
    test("an unknown field is refused", () => {
        expect(() => read("t.json", { namespace: "test", NO_SEED: { ...entry, hint: "x" } })).toThrow("has a field it can't")
    })
    test("a missing field, a bad source or severity, or a malformed code is refused", () => {
        const { title: _, ...untitled } = entry
        expect(() => read("t.json", { namespace: "test", A: untitled })).toThrow("needs \"title\"")
        expect(() => read("t.json", { namespace: "test", A: { ...entry, source: "user" } })).toThrow("source")
        expect(() => read("t.json", { namespace: "test", A: { ...entry, severity: "bad" } })).toThrow("severity")
        expect(() => read("t.json", { namespace: "test", A: { ...entry, code: "TERRA-TEST-1" } })).toThrow("TERRA-<AREA>-<NNN>")
        expect(() => read("t.json", { namespace: "test", A: { ...entry, expected: false } })).toThrow("expected is true")
        expect(() => read("t.json", { namespace: "test", lower: entry })).toThrow("SNAKE_CASE")
        expect(() => read("t.json", { NO_SEED: entry })).toThrow("namespace")
    })
    test("a catalogue holds one area's codes", () => {
        expect(() => read("t.json", { namespace: "test", A: entry, B: { ...entry, code: "TERRA-OTHER-002" } })).toThrow("in TEST's catalogue")
    })
    test("a code used twice, in one catalogue or two, is refused", () => {
        expect(() => checkAll([read("a.json", { namespace: "a", A: entry, B: entry })])).toThrow("is a.json: A's already")
        const other = read("b.json", { namespace: "b", A: { ...entry, code: "TERRA-OTHER-001" } })
        expect(() => checkAll([read("a.json", { namespace: "a", A: entry }), other, { ...other, file: "c.json", area: "THIRD" }])).toThrow("is b.json: A's already")
    })
    test("an area belongs to one catalogue", () => {
        expect(() => checkAll([read("a.json", { namespace: "a", A: entry }), read("b.json", { namespace: "b", B: { ...entry, code: "TERRA-TEST-002" } })])).toThrow("area TEST is a.json's already")
    })
})
