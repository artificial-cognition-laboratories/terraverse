// What every suit's drawn with. A piece is round its bone (ItemDef.fitted): the joint at 0, y up, z ahead, x away from the
// body for a limb, in sixteenths; cells are halves of one.

export type Fitted = Partial<Record<FigureBone, Shape>>
export type Span = readonly [from: number, to: number]

/** A sheet by where its sides are, not its middle: what's drawn round a box is read off that box. */
export const sheet = (x: Span, y: Span, z: Span, material: ArtMaterial, bevel = 0) => {
    const mid = (s: Span) => (s[0] + s[1]) / 2, long = (s: Span) => s[1] - s[0]
    return shape.box({ at: [mid(x), mid(y), mid(z)], size: [long(x), long(y), long(z)], bevel: bevel, material: material })
}

/** A stud half a sixteenth across. */
export const rivet = (material: ArtMaterial, x: number, y: number, z: number) => shape.box({ at: [x, y, z], size: [0.5, 0.5, 0.5], material: material })

/** What's cut away: never seen, so of anything. */
const HOLLOW = art.of("steel")
export const hole = (x: Span, y: Span, z: Span) => sheet(x, y, z, HOLLOW)

/** Hollowed for the limb inside it, and so open where it's flush with it: the inside of a thigh, under an arm. The body's
 * lined there (`under`), so what shows is the suit's own. */
export const round = (limb: number, ...parts: Shape[]) =>
    shape.union(...parts).cut(shape.box({ at: [0, -5.5, 0], size: [limb, 12, limb], material: HOLLOW }))

/** What covers the head but for the face: a hood, a coif. `face` is its opening; `dark` what's seen in it with no head there. */
export const hood = (material: ArtMaterial, dark: ArtMaterial, face: { readonly x: number; readonly y: Span }, ...parts: Shape[]) => shape.union(
    shape.union(sheet([-4.5, 4.5], [-0.5, 8.5], [-4.5, 4.5], material, 1), ...parts).cut(hole([-face.x, face.x], face.y, [2, 7])),
    sheet([-face.x, face.x], face.y, [1.5, 2], dark),
)

/** A hem cut in points along x, hanging to y from `top`, both before and behind. */
export const dagged = (x: Span, y: number, top: number, z: number, material: ArtMaterial) =>
    shape.union(...Array.from({ length: Math.floor((x[1] - x[0]) / 1.5) }, (_, i) => sheet([x[0] + i * 1.5, x[0] + i * 1.5 + 1], [y, top], [-z, z], material)))
