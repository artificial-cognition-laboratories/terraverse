---
title: art
description: "Pictures drawn from code: how a substance looks, a shape's icon, a block's face, and textures placed by hand. Light, camera and palette are the game's, so everything matches."
---

# art

Pictures, drawn from code. No image files to make and none generated outside your mod's source:
say how a substance looks, and art draws a [shape's](/docs/mods/api/shape) icon or a block's face
from it. Every picture is a texture, which a block's `texture` or an item's `icon` takes.

```ts
interface ArtApi {
    material(def: ArtMaterialDef): ArtMaterial               // how a substance looks
    icon(shape: Shape, opts?: { view?; size? }): ArtTexture  // a shape as the inventory shows it
    surface(material: ArtMaterial, opts?: { size? }): ArtTexture   // a material on a block's face
    rings(def: { wood; bark; count?; size? }): ArtTexture    // a log's end
    texture(def: ArtTextureDef): ArtTexture                  // pixels placed by hand
}
```

`icon`, `surface`, `rings` and `texture` are called while your mod loads, and throw
`CONTENT_SEALED` after. A bad definition throws `ART_INVALID`, saying where.

## Drawn once, when it's prepared

Drawing is slow (an icon traces every pixel through its shape), so nothing is drawn when a
world starts. [`terra prepare`](/docs/cli/prepare) loads your mods once and draws every
picture and held shape they ask for; a world's start looks each one up, by what it's made of.
Change a shape or a material and only that is drawn again. [`terra publish`](/docs/cli/publish)
carries your mod's drawings in `baked/`, so a server that installs it draws none of them.

A start that asks for a picture prepare didn't draw stops with `ART_NOT_BAKED`: prepare
again. Your code runs the same either way, so a picture can't depend on anything that changes
between loads (the time, a random number): it's drawn from what the mod says, once.

## Materials

A material is a substance and how it looks. The substance is what it is, so what it weighs and
how it breaks come from [matter](/docs/mods/api/content#substances); the rest is a ramp of colours.
Oak and birch are both `wood`, and look different.

```ts check
const oak = art.material({
    matter: "wood",
    base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"],   // darkest first
    pattern: { grain: { along: "y", scale: 2.5, wobble: 0.4 } },
})

const bronze = art.material({ matter: "bronze", base: [/* … */], metal: 0.9, rough: 0.35 })
const flint = art.material({ matter: "silica", base: [/* … */], pattern: { crystals: { size: 1.6, mix: 0.9 } } })
```

What tools are made of has its look already, the same in every mod: `art.of("bronze")`, or with
any field changed, `art.of("iron", { rough: 0.6 })`. [content.materials](/docs/mods/api/content) lists them.

| Field | |
|---|---|
| `matter` | The substance: `"wood"`, `"bronze"`, `"silica"` |
| `base` | 1–8 colours, darkest first. Every pixel drawn of it is one of these, or its shadow |
| `pattern` | How its surface varies (below). None: plain |
| `worn` | the colour that shows where its edges are rubbed, in patches: bare steel under paint. In the world only, not the icon |
| `fleck` | 0 to 1 (1): how much each cell of a shape in the world differs from the next; low for polished plate |
| `rough` | 0 polished to 1 matte (0.8): how tight its highlight is |
| `metal` | 0–1 (0): how much it shines like metal |
| `glow` | Lights itself: fire, embers. Shadow and light don't touch it |

Patterns, in sixteenths of a metre, each optional, adding together:

| Pattern | |
|---|---|
| `blotch: 0.5` | Soft, large variation, 0–1 |
| `grain: { along, scale, wobble, lines }` | Streaks along `"x"`, `"y"` or `"z"` of the part's own frame, so a haft's grain runs along the haft however it's turned |
| `crystals: { size, mix }` | Flat facets: knapped flint, granite |
| `bricks: { w, h, mortar }` | Courses of bricks, each its own tone |
| `weave: { scale, mix }` | Over and under, light and dark by turns: mail, cloth |
| `speck: 0.05` | Single dark specks |
| `flicker: 0.9` | How much a glowing material moves |

Take colours near the game's own: a low-contrast, warm palette. Beside the game's blocks in
`terra art render --with stone,log` is where to judge them.

## The style stage

In the world a shape's cells are shaded by its form: hollows and joins darker, edges lighter, no two
cells quite alike, all from the material's own colours. Five or six with real steps between them show it best.

`icon` and `surface` go through one stage, the same for every mod: an orthographic camera, light
from the top-left, soft shadows and occlusion, every pixel a colour of its material's ramp, an
inner edge where one part stands in front of another, and a line round the whole. None of it has
a setting. That's the point: a mod says what a thing is, and it comes out looking like the game.

A recess falls below its material's ramp into shadow tones, its darkest colour deeper, so a
furnace's mouth reads even in stone that's nearly one colour.

## Icons

```ts check
content.items.create("tools:bronze_pickaxe", { shape: pickaxe })                    // icon: art.icon(pickaxe)
content.items.create("tools:anvil", { shape: anvil, icon: art.icon(anvil, { view: "iso" }) })
```

An item with a shape has its icon drawn from it. `art.icon` is for choosing otherwise: `view`
`"front"` (the default, as a tool lies in the hand) or `"iso"` (from above and to the side, as the
inventory shows a block), and `size` 32 (the default) or 16. The icon frames the shape to fill
the picture, whatever its size.

## Faces

```ts check
const granite = art.material({ matter: "granite", base: [/* … */], pattern: { crystals: { size: 1, mix: 0.3 } } })
content.blocks.create("quarry:granite", { matter: "granite", texture: art.surface(granite) })

content.blocks.create("woods:oak_log", {
    matter: "wood",
    texture: { top: art.rings({ wood: oak, bark: bark }), sides: art.surface(bark) },
})
```

A face is a metre of the material, unlit (the world lights it), its pattern wrapping so it tiles
without a seam.

## Textures by hand

`art.texture` paints pixels you place: a palette of letters, grids of them, and a few
procedural layers (`fill`, `noise`, `grain`, `speck`, `rows`, `border`, `bevel`, `outline`).
Use it for what isn't a solid: a map, a banner, a sign's face.

```ts check
const planks = art.texture({
    palette: { s: "#7a4f2a" },
    layers: [
        { grain: ["#a8743f", "#b5824a", "#c0905a", "#c99b63"], along: "x", seed: 3 },
        { rows: Array.from({ length: 16 }, (_, y) => (y % 4 === 3 ? "s".repeat(16) : ".".repeat(16))) },
    ],
})
```

## Seeing it

`terra art render` draws every block and item your mod declares onto one sheet,
`.terra/art/sheet.png`: an item large and at hotbar size, a block as a cube, flat and tiled.
`--with <blocks>` puts the game's own beside yours.
