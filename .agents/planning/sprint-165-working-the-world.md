# Sprint 165: working the world

Fine voxels make the world better and using it harder. Minecraft is easy because the unit of intent is the
unit of the world: a click is a block is a decision. Ours is a sixteenth, which nobody can aim at, so **the
player never addresses a voxel.** They hold a tool in a mode and say what they mean (a hole here, flat ground
to this level, a wall from there to there); the game turns it into sixteenths. Agreed with Cody 11 Dec 2026,
to be built slowly, together, a piece at a time: "the one true thing MC has over this game right now is
interaction".

**The line between sim and arcade:** the inputs and outputs are simulated (mass, material, time, where the
waste goes); the motor control is arcade (aiming, choosing which cell, ordering, snapping). The player
decides what and where; the game does how.

**The measure:** a new player, no wiki, a forest and an axe: a dug hole, a small base cut into a hillside,
and a crude shelter, in five minutes. Timed every step, by Cody in game.

## Decisions

- **Matter enters the world three ways,** and a material's properties say which it allows (a table, never a
  recipe):

  | Way | What it is | Of |
  |---|---|---|
  | **Poured** | Loose matter by the brush, settling at its angle of repose | Dirt, sand, gravel, rubble |
  | **Laid** | Stock in standard shapes, snapped | Beams, planks, cut stone, bricks, rough stone courses |
  | **Formed** | Loose or wet matter held in place till it sets | Rammed earth in plank formwork, cob, mortar, later concrete and casting |

  Wood is only laid. Stone is all three. Metal is cast into bars, later rolled and drawn into sections: stock.
- **One player grid, a quarter block** (4 sixteenths): what stock snaps to, the brush's cell, a level's
  step. Sixteenths are the fine layer, behind deliberate tools (chisel, smoothing) and a modifier.
- **Stock sizes are set by what a body can lift,** not the grid: granite is 2.7 t a cubic block, so cut stone
  is a quarter-block cube (~42 kg) and its halves and lengths. A stone house is slow and heavy; a sled is
  wanted early.
- **The tool in hand is the mode.** A tool's modes sit on a **minibar** over its hotbar slot; Alt+wheel steps
  through them, Alt+1–9 picks one. No F menus for choosing how a tool works.
- **One brush, three verbs.** Dig takes matter inside it, fill pours loose matter from the inventory lowest
  first, flatten does both to a level. The brush lies on what's looked at: the floor is a pit, a face a
  tunnel. Its footprint is always shown, and it takes the highest cells first, so a hole's floor stays level.
- **Earthworks work to a level, never a volume.** A datum is set (a click, or the feet) and kept, shown as a
  faint plane; fill stops at it, flatten cuts to it, and what isn't needed stays in the bag.
- **Loose matter slumps.** Poured ground lies at its angle of repose (`pile/`), tamped a little steeper,
  never vertical: a vertical edge needs a wall. That is what stone is for.
- **Laying draws, it doesn't drop.** Drag a run of beams, drag a plane of planks, snapped to ends and faces:
  a wall is a gesture or two.
- **Whatever was laid comes back whole, and cheaply.** Struck, a placed plank returns as the plank, not its
  sixteenths. Breaking the world costs effort; undoing your own work doesn't.

## Open

- **Is laid stock a piece, or sixteenths that remember they were laid?** Settles undo, what a raycast hits,
  and structural strength later, for every material. Wanted before step 4.
- **Inventory by mass.** Rates are kg/s and stock is weighed, but the inventory still counts (`core:scoop`,
  four to a block). When it moves to mass.

## Steps

Each its own design pass with Cody before it's built.

1. **Tool minibars.** Below.
2. **The dig brush, right.** Lies on floor or face; highest first; footprint and next cells shown; rate by
   tool × material in kg/s; a pick that takes rock as rubble.
3. **Levels and fill.** The datum; flatten to it; fill from the inventory, lowest first; slump; tamping.
4. **Wood, from a forest with an axe.** Felled and bucked into beams and rough planks without a bench;
   laying by drag with snapping; taken back whole. (Cutting is sprint 123's, felling 152 and 156's.)
5. **Five minutes, timed.** Hole, hillside base, shelter. Fix what the clock shows.
6. **Stone.** Rubble laid as rough courses (thick, low, no mortar); a chisel cutting stone blocks; their weight.
7. **Formed.** Rammed earth: planks as formwork, earth poured and tamped, the planks taken back.

### Step 1: tool minibars

What's there: the shovel's Dig and Flatten (`digs.json` operations) are picked from an F radial
(`DigScreen.vue`, sprint 124); the axe and saw's forms and sizes from F's cut menu (`cuts.json`, sprint 123).
Building (Tab, sprint 70) puts the shapes on the hotbar's keys and the items on Alt+1–9 (`game.cpp`'s
`updateSlots`, `ShapeBar.vue`).

- **A tool's modes are data,** read from the tables that already own them (a dig tool's operations, a cutting
  tool's forms); nothing new in `forms.json` until a third kind wants it.
- **The server keeps each player's mode per tool form** and tells the page the held tool's modes and its
  chosen one (a UI value), as `Digs::choose` does now. The page renders `null` until told.
- **The minibar** is a kit-built strip of small cells over the selected hotbar slot: icon, name on the chosen
  one, its Alt number. Shown only while a tool with modes is held.
- **Alt+wheel** steps the mode (the hotbar's wheel is left alone), **Alt+1–9** picks it.
- **Client:** its own leaf in `client/world/` (input to verb, the UI value read); `game.cpp` gets one member
  and one call, no more logic there (it's a god file: it only shrinks).
- The axe and saw's cuts come first (Cody, 11 Dec): every cut a cell, whole blocks first, then each form in each
  size, drawn as the member it gives. F's cut menu goes. The shovel's F radial follows.
- **One rule everywhere:** the number keys are always the hotbar, Alt always the held tool's modes. Building
  (Tab, sprint 70) goes, freeing Tab: it was the first look at this problem (Cody, 11 Dec).
- A row of cells over the held slot, its chosen one named above it.

## Built

**Step 1, the axe's cuts (11 Dec):**
- `client/world/tools/Modes`: what's held offers (a cutting tool: whole, then every form × size, from the UI value
  "cut"), stepped by Alt+wheel, picked by Alt+1–9, sent as `cut.choose`; nothing predicted. `game.cpp`: a member
  and one call in `processItemSelection` (while building, Alt is still the hotbar's, until building goes).
- `Minibar.vue` over the selected slot: each cut drawn as its member in the first wood listed, the chosen named.
- F's cut menu gone (`CutScreen.vue`, the `cut` screen, `Cutting::menu`).
- Checked: engine built, UI typecheck, fell check 14/14. Not seen in game.
- The minibar is a wheel, three wide: the chosen cut over the slot, its neighbours either side (smaller, dimmer),
  sliding as it's stepped; a wrap moves cells round the back unseen. Its name over it, n/12 under it.
- Building (Tab) and the machine editor (`) unbound, not removed: `keymap_tools` and `keymap_workshop` default to
  nothing and left the settings' list (Cody: "forget all of that for now, don't delete it").
- Twelve cuts, so Alt+1–9 reaches nine; the rest are the wheel's. The row sits in the HUD's column, so the
  hearts move up while a tool with modes is held.
