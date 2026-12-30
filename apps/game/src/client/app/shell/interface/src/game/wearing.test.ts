import { describe, expect, test } from "bun:test"
import { describeUse } from "./wearing"

const plate = { mass: 9.28, stops: { cut: 0.85, pierce: 0.72, blunt: 0.5 }, uses: 600 }

describe("what a worn thing's tooltip says", () => {
    test("armour: what it stops by kind, its weight, and how many hits it stands", () => {
        expect(describeUse({ tool: null, armour: plate }, 0)).toEqual(["Stops 85% of a cut, 72% of a stab, 50% of a blow", "Weighs 9.3 kg", "600 hits"])
        expect(describeUse({ tool: null, armour: plate }, 32768)).toContain("About 300 of 600 hits left")
    })

    test("a tool: the rock it bites, and its uses; anything else: nothing", () => {
        expect(describeUse({ tool: { uses: 500, bites: 3 }, armour: null }, 0)).toEqual(["Bites hard rock, as granite", "500 uses"])
        expect(describeUse({ tool: null, armour: null }, 0)).toEqual([])
    })
})
