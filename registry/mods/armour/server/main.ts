// Armour: a construction (how it's made) by material by slot, each piece drawn on the bones it's worn on (sprint 205).
// What a construction takes, and what a piece of it stops, weighs and stands, is the engine's to work out
// (assets/world/armour.json, library/universe/matter/gear); here's how each looks and what it's made from.
import { kitOf, smooth, type Construction } from "./looks"
import { paddedTag, recipe, Stock } from "./making"
import { ceramic } from "./suits/ceramic"
import { fur } from "./suits/fur"
import { leather } from "./suits/leather"
import { mail } from "./suits/mail"
import { modern } from "./suits/modern"
import { padded } from "./suits/padded"
import { plate } from "./suits/plate"
import { scale } from "./suits/scale"

const LOOKS: readonly Construction[] = [padded, leather, scale, mail, plate, modern]
/** What's cut its own way, whatever else its construction's made of. */
const OWN: Partial<Record<GearMaterialId, Construction>> = { fur: fur, ceramic: ceramic }
/** The slots whose icon wants to be seen from a corner: a pair of boots straight on is two posts. */
const ANGLED: ReadonlySet<WearSlot> = new Set(["feet", "hands"])

const stock = Stock(smooth)
const nameOf = (material: string, look: Construction, slot: WearSlot) =>
    `armour:${[material, look.named, look.pieces[slot].name].filter(w => w).join("_")}` as ItemName

for (const usual of LOOKS)
    for (const material of content.materials.for(usual.made)) {
        const look = OWN[material.id] ?? usual
        const kit = kitOf(look, material)
        const of = stock(look.made, material)
        for (const slot of Object.keys(look.pieces) as WearSlot[]) {
            const piece = look.pieces[slot]
            const name = nameOf(material.id, look, slot)
            content.items.create(name, {
                description: [material.name, look.named, piece.name].filter(w => w).join(" "),
                wear: slot,
                armour: look.made,
                of: material.id,
                fitted: piece.fitted(kit),
                under: kit.under,
                ...(ANGLED.has(slot) ? { view: "iso" } : {}),
                ...(look.made === "padded" ? { tags: [paddedTag(slot)] } : {}),
            })
            if (of) recipe(name, look.made, slot, of, material.group === "edge" ? nameOf("steel", look, slot) : null)
        }
    }
