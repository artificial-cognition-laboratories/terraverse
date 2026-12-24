// The stock forms, held to the table the engine is held to too (apps/game/assets/misc/forms.json): a block laid as a
// stair by a scene and one placed as a stair by a player are the same stair.
import { expect, test } from "bun:test"
import { forms } from "../../src/runtime/api/shape/forms"
import golden from "../../../game/assets/misc/forms.json"

test("every stock form, each way it faces and upside down, is the golden table's", () => {
    const table = golden.forms as Record<string, Record<string, string>>
    expect(Object.keys(table).sort()).toEqual([...forms.names].sort())
    for (const name of forms.names)
        for (const facing of ["north", "east", "south", "west"] as const)
            for (const upside of [false, true]) {
                const q = forms.quarters({ shape: name, facing: facing, upside: upside })
                expect(`${name} ${facing}${upside ? " upside" : ""} ${q.toString(16).padStart(16, "0")}`)
                    .toBe(`${name} ${facing}${upside ? " upside" : ""} ${table[name]![`${facing}${upside ? " upside" : ""}`]}`)
            }
})
