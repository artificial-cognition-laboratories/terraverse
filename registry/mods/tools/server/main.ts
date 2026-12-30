// The tools and weapons: every form in every material that takes it. Each says its form and what it's of:
// what it does is the form's (the engine's forms.json), and how well, how long and against what rock follows from the
// material (library/universe/matter/gear). A gem's or carbide's is an edge set in the steel tool.
import { kitOf } from "./looks"
import { PATTERNS, patternOf, pieceOf } from "./making"
import { type MadeForm, SHAPES } from "./shapes"
import { WEAPONS } from "./weapons"

const named = (material: GearMaterialId, form: MadeForm) => `tools:${material}_${form}` as const

function create(material: GearMaterial, form: MadeForm) {
    const edge = material.group === "edge"
    content.items.create(named(material.id, form), {
        description: `${material.name}${edge ? "-edged" : ""} ${form}`,
        shape: SHAPES[form](kitOf(material)),
        grain: form in WEAPONS ? 64 : undefined, // (a blade's thinner than a tool's head)
        form: form,
        of: material.id,
    })
}

const EDGES = 2 // pieces set in a steel tool

for (const form of Object.keys(PATTERNS) as MadeForm[])
    for (const material of content.materials.for(form)) {
        create(material, form)
        const piece = pieceOf(material)
        const makes = named(material.id, form)
        if (material.group === "edge")
            content.recipes.create({ makes: makes, from: [named("steel", form), ...Array<RecipeThing>(EDGES).fill(piece)] })
        else
            content.recipes.create({ makes: makes, pattern: patternOf(form, material.id), key: { m: piece, s: "core:stick" } })
    }
