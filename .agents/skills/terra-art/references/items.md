# Items

An item is a hand-sized thing built as a **shape**: parts, each of an `art.material`, in
sixteenths of a metre (x right, y up, z toward you), on a 16 × 16 picture. Its icon is drawn
from the shape, and the hand holds the shape itself. **The silhouette is the item.**

The reference: `registry/mods/tools/server/` (`looks.ts` for materials, `main.ts` for a flint
axe and a bronze pickaxe).

## Building a tool

```ts
import { flint, hide, oak } from "./looks"

// built upright: haft along x = 8.5, head at the top; then leant over as a whole
const axe = shape.union(
    shape.capsule({ from: [8.5, 0.5], to: [8.5, 14.8], r: 0.85, r2: 0.75, material: oak }),
    shape.prism({
        points: [[9, 13.4], [9, 9.6], [6.4, 8.4], [3.4, 6.6], [2.4, 7.8], [2.1, 11.4], [2.6, 15.0], [3.6, 15.6], [6.2, 14.2]],
        depth: 1.8, bevel: 0.6, material: flint,
    }),
    shape.box({ at: [8.5, 11.5], size: [2.3, 3.4, 2.3], bevel: 0.5, material: hide }),
).turn(-32)

content.items.create("mymod:flint_axe", { description: "Flint axe", shape: axe, tool: true })
```

- **Three parts:** a haft (`shape.capsule`, from y 0.5 to ~14.5, r 0.75–0.9), a head, and the
  binding between (`shape.box`, a contrasting material: lashing, a ferrule). The binding is
  what makes a stone tool read as made.
- **Build it upright, then `.turn(-32)`** the whole union: the haft runs bottom-left to
  top-right in the icon, as every tool in the game does.
- **The head's form:** an outline as points is `shape.prism` (blades: axe, knife, shovel's blade;
  depth 1.5–2, bevel ~0.6); a bent bar is `shape.arc` or a crescent `shape.prism` (pick, sickle);
  a block is `shape.box` with a bevel (hammer, mallet). Keep a head at least ~1.6 thick across
  the picture, or it goes dark and vanishes at 1×.
- **Hand-sized:** the head is at most about a third of the haft's length.
- **`tool: true`** for anything used in the hand: it stacks to 1, goes in the creative Tools tab,
  and the figure doesn't punch with it. Leave it off for materials and parts.
- **Materials carry the look:** knapped stone is `crystals` (size ~1.6, mix ~0.9), `rough` ~0.25;
  metal is `metal` 0.8–0.9, `rough` ~0.35; wood is `grain` along `"y"`, which follows each part.
  Copy `looks.ts` from the reference rather than inventing ramps.

## How the hand holds it

Nothing says where an item is held: the engine reads it from the voxels (`grip.cpp`), the same
rule for every item.

- **The long axis is the haft:** the direction the filled cells spread most, in the picture's
  plane. So the haft must be clearly the longest dimension. A head as wide as the haft is long
  (a wide pick, a broad shovel blade) can steal the axis; keep it narrower.
- **The fist closes at the light end:** the end of that axis farther from the centre of mass.
  The head must be the heavy end, so give the haft nothing bulky at its foot (a pommel, a
  T-grip) that outweighs the head.
- **The edge faces the heavy side:** an axe's blade, off to one side of the haft, faces forward.
  A head even on both sides (pick, shovel) is a coin toss which way it faces. That's fine while
  it looks the same either way.
- It's carried at one angle for every pose: the haft tipped 40° down from the fist, the head
  ahead of the knee. That's the engine's (TEMP), not yours to tune per item.

The sheet's **held** view shows the result; check it before handing over.

## Getting it in game

A world loads only the mods its `server/package.json` names; the menu lists profile mods but
can't add them to a world yet.

1. In `~/.terraverse-dev/profiles/<profile>/worlds/<World>/server/package.json`, add the mod
   as `"<name>": "file:<absolute path to the mod>"` under `dependencies` (keep a `.bak` the
   first time). If its dependencies are registry versions rather than `file:` paths, the world
   has the game's mods as they were when it was made; swap them for `file:` paths to
   `registry/mods/*` in the checkout to get the current ones.
2. `terral prepare` in that `server/` folder. It should print ready.
3. Tell the person: restart the world, the item is in creative under Tools (or search its
   name). Ask them to check the hotbar icon, first person, third person from behind, and that
   it's shaded at night. There's no command to give an item yet.

## Judging it

- At 1× the silhouette reads: haft, head and binding each distinct.
- The head stands out from the haft: a different material and value.
- If a part vanishes at 16 px, make it bigger; never thinner than r 0.7.
- A blade (shovel, knife) is drawn flat-on, its face to the camera, so its outline reads.
- Held: the hand at the haft's foot, the head out at the far end, the blade forward.
