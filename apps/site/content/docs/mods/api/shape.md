---
title: shape
description: "Solids built from a few primitives, in sixteenths of a metre, every part of a material. What a thing is shaped like; its icon, and later what's held in the hand, follow from it."
---

# shape

What a thing is shaped like. A shape is a solid built from a few primitives, every part of a
[material](/docs/mods/api/art#materials), in the world's own grain: sixteenths of a metre. Give
it to [content](/docs/mods/api/content#items) and the rest follows: the icon is drawn from it,
and later the model in the hand, the item lying on the ground and its mass.

```ts check
const oak = art.material({ matter: "wood", base: ["#5a3a20", "#8a5d34", "#a8743f", "#c0905a", "#d0a46c"] })
const bronze = art.material({ matter: "bronze", base: ["#4a2a14", "#7a4c22", "#a86e34", "#cf9a52", "#ecc887"], metal: 0.9 })

const pickaxe = shape.union(
    shape.capsule({ from: [3.5, 1], to: [10.6, 10.8], r: 0.85, material: oak }),         // the haft
    shape.arc({ at: [5.7, 4.4], radius: 8, r: 1.35, from: 108, to: -10,                 // the head, bent round
                taper: 0.75, depth: 0.8, material: bronze }),                           //   a point below it
)

content.items.create("tools:bronze_pickaxe", { shape: pickaxe })
```

## Units and axes

Sixteenths of a metre, the finest grain the world has: a pickaxe 16 long is a metre. The axes
are the world's: **x right, y up, z toward you**. A point is `[x, y]` (z is 0) or `[x, y, z]`.
Turns are degrees, counter-clockwise looking down the axis: a number turns about z, in the
picture's plane; `[x, y, z]` turns about x, then y, then z.

## Primitives

```ts
interface ShapeApi {
    // A box centred `at`, `size` [w, h, depth], its edges rounded by `bevel`.
    box(def: { at; size; bevel?; rotate?; material }): Shape

    // A rod from one point to another, radius r tapering to r2: a haft, a leg.
    // Its material's grain runs along it.
    capsule(def: { from; to; r; r2?; material }): Shape

    // A cylinder centred `at`, radius r, h long along `axis` ("z" by default).
    cylinder(def: { at; r; h; axis?; rotate?; material }): Shape

    sphere(def: { at; r; material }): Shape

    // A bar bent round `at`, from one angle to another (0 right, 90 up), thinning toward
    // both ends by `taper` (0–1) and flattened in z by `depth`: a pick's head, a sickle.
    arc(def: { at; radius; r; from; to; taper?; depth?; material }): Shape

    // An outline in x, y (three or more points, in order, either way round), `depth` thick,
    // its edges rounded by `bevel`: a blade, a leaf, a sign.
    prism(def: { points; depth; bevel?; z?; material }): Shape

    // Every part. Where they overlap, the nearer surface shows.
    union(...shapes: Shape[]): Shape

    // A union melted together over k: a lump, a flame.
    blend(k: number, ...shapes: Shape[]): Shape
}
```

## Making one from another

```ts
interface Shape {
    cut(other: Shape): Shape                  // this, with other taken away: a furnace's mouth
    and(other: Shape): Shape                  // only where both are: a blade's curved edge
    turn(deg: ShapeTurn, about?: ShapeVec): Shape   // about [8, 8, 0] unless told
    move(by: ShapeVec): Shape
}
```

A shape is a value: making one changes nothing, and the same shape can be used twice. Build a
thing the easy way round and place it after. An axe is easiest upright, so it's built upright
and leant over as a whole:

```ts check
const axe = shape.union(
    shape.capsule({ from: [8.5, 0.5], to: [8.5, 14.8], r: 0.85, material: oak }),
    shape.prism({ points: [[9, 13.4], [9, 9.6], [6.4, 8.4], [3.4, 6.6], [2.4, 7.8],
                           [2.1, 11.4], [2.6, 15], [3.6, 15.6], [6.2, 14.2]],
                  depth: 1.8, bevel: 0.6, material: flint }),
    shape.box({ at: [8.5, 11.5], size: [2.3, 3.4, 2.3], bevel: 0.5, material: hide }),
).turn(-32)
```

## Say what it's made of, not what it looks like

Every part names a material, and a material names its substance: the haft is wood and the head
bronze. How it looks follows from that, and so will what it weighs and how it breaks. There's no
colour on a shape and no light or camera to set: the [style stage](/docs/mods/api/art#the-style-stage)
draws every shape the same way, so your tools sit beside everyone else's.

A bad shape throws `SHAPE_INVALID`, saying which and where: `box.size is above 0 on every side`.
