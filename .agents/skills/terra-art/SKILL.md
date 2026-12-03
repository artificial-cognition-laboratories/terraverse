---
name: terra-art
description: Make Terraverse blocks and items with art drawn from code (the `shape` and `art` globals, and content.blocks / content.items in a TypeScript mod), and get them looking right by rendering and reading a sheet, then in the player's hand in game. Use when asked to make, draw, texture or restyle a block, an item, a tool or a set of them for Terraverse, or to make art for a mod. Never hand-writes or generates PNG files.
---

# Terraverse art

Blocks and items are declared in a mod's TypeScript, and their pictures are drawn there too. An
item is a **shape** (parts of real materials); a block is a material's surface. The game's style
stage does the light, shadow, palette and outline. No image file is ever made by hand or by a
model. You look at your work by rendering a sheet and reading the image; the person looks at it
in game.

## The loop

1. **A mod in the player's profile.** Use the one you're asked to, or make one:
   `terral mod init <name>` (from a Terraverse checkout) makes it in
   `~/.terraverse-dev/profiles/<profile>/mods/<name>`. Never in a temporary folder.
   Materials go in `server/looks.ts`, declarations in `server/main.ts`.
2. **Write** the materials, then the shapes or faces, then the declarations.
3. **`terral check`** in the mod: typechecks against the mod API and loads it dry. Fix until it
   passes.
4. **`terral art render`** in the mod writes `.terra/art/sheet.png`; read it with the Read tool.
   An item shows large, at 1× and 2× as the hotbar draws it, and **held**: the shape as the hand
   holds it. `--with stone,log` puts the game's blocks beside yours; `--match <text>` narrows it to what you're working on, and the `--with` blocks stay: use both while iterating.
5. **Judge the sheet** against the checklist; change; go to 3. Two or three rounds is usual.
6. **Get it into a world** (step by step in `references/items.md`): a world loads only the mods
   its `server/package.json` names, so add the mod there as a `file:` path and run
   `terral prepare` in that `server/` folder. The person restarts the world.
7. **The person checks it in game.** Never launch the game on their desktop. Say exactly what to
   look at (hotbar icon, first person, third person from behind, at night) and wait for their
   report. Done is their "looks right", not your sheet.

## The checklist

- [ ] **It matches the game:** the same warmth, saturation and low contrast as the `--with`
      blocks. Colours from `references/palette.md`.
- [ ] **It's lit from the top-left.**
- [ ] **It reads small:** an item is recognisable at 1×; head, haft and binding each distinct.
- [ ] **It's what it's made of:** a block's or part's `matter` is what it physically is.
- [ ] **Held, it's held right** (items): on the sheet's held view the haft is the long axis and
      the head is at the far end from the hand. See "How the hand holds it" in `references/items.md`.
- [ ] **Blocks tile:** no seam or stripe lines up across the 3 × 3 patch, unless it's meant to.

## Blocks or items

- An **item**: read `references/items.md` (building a tool, the tool flag, how it's held,
  getting it in game). The reference is `registry/mods/tools` in a checkout.
- A **block**: read `references/blocks.md`. One material is `art.surface(material)`; a log's
  end is `art.rings({ wood, bark })`. `examples/workshop/` is a block mod to this standard.
- A **part or machine** (a wheel, a buggy): read `references/machines.md`.
- Either way, colours from `references/palette.md`; `apps/site/content/docs/mods/api/art.md` is
  the API.

## Rules

- Never write or generate a PNG; everything is drawn by `art` from the mod's source.
- `art.texture` (pixels by hand) is only for flat things that aren't solids: a map, a sign.
- Names are `prefix:lower_case` under the mod's own prefix; `description` is what players read.
- Tools only show, stack (to 1) and are held: digging by tool × material isn't wired. Don't
  promise behaviour.
- Never change the engine to make one item sit right: the hold is derived from the shape for
  every item. If an item holds wrong, change its shape; if the rule is wrong, raise it.
