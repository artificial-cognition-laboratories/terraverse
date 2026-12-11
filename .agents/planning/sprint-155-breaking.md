# Sprint 155: breaking

The world stops being static where it's struck: a hit knocks real pieces off what it hits, in what they were
made of, out of where they were, and what's left loose falls. Wood first (the axe), then bullets, then blasts.
Agreed with Cody 10 Dec 2026, after the arms (sprint 154): "the end game is the world destructible and
editable: shooting the trees or the ground breaks it and it moves naturally".

## The flow (wood)

1. Hold an axe, look at a trunk, dig: the figure swings it (a recorded chop, Kimodo), and the bite is
   taken the moment the axe lands, not when the button's pressed.
2. The bite's sixteenths leave the trunk as chips: small voxel pieces in the trunk's own colours, out of
   the notch and away from the swing, tumbling, bouncing on the ground, lying a moment, gone.
3. (Later steps) a bite that leaves a piece hanging by nothing drops it as a chunk; bullets and blasts are
   hits too.

## The primitive: a hit

**A hit is a place, a direction and an energy.** It takes sixteenths out of what it strikes by the
material's toughness (J/m², already on every substance), and what it took goes three ways by size:

| Tier | Size | Where it runs | What it is |
|---|---|---|---|
| **Chips** | a sixteenth or two | the client, for show | Most of what a hit takes. Thrown along the hit, bounce, rest, fade. No network cost: the client is told which cells went, and makes them itself |
| **Chunks** | a piece knocked loose | the server, Jolt | Real bodies (the rubble's and felled trees' machinery): tumble, collide, harm. At rest, decided: laid as cut shapes or loose matter, never left to Jolt |
| **Collapse** | what's left unsupported | the server | After a hit, the sixteenths near it are flood-filled: a piece joined to nothing falls as a chunk (felling's rule, everywhere) |

**Mass is conserved by the server, never by the chips.** Chips are a picture of what the hit took; the
matter itself goes where it already goes (the bite's wood today; loose matter at the foot later: "waste
always lands somewhere").

## Decisions

- **The hit is told, not inferred.** A cut, a dig or a block placed also changes shapes, and mustn't
  spray chips. The server sends `TOCLIENT_HIT` (protocol bumped) to players near it: the content, the
  cells taken per node (a 16³ mask, compressed), where it came from and how hard. On the blocks' channel,
  so it's ordered with the node changes it describes. The client makes chips from the mask, so ordering
  never decides what flew.
- **Chips are the client's, and cheap.** Instanced cubes, a sixteenth (or two, merged, to stay under a
  cap) a side; each its texel of the block's own texture (a node's 16 px face is its 16 sixteenths: a
  cell's colour is exactly its texel), lit by the light where it is. Their own physics, not Jolt: gravity,
  drag, the map's cells as walls at sixteenths, bounce and friction; at rest a moment, then they shrink
  away. A cap on how many live at once (oldest go first).
- **Thrown by the hit.** Out of the face along its open side, plus the hit's direction, faster the harder
  it struck and the nearer the cell was to where it landed; a little spin.
- **The swing is recorded.** `chop`, a strike role played when what's held has a felling form, in place
  of a punch. Its clip's hit frame is when the client sends the chop; the dig's own timer no longer
  decides. Remote players see the swing as they see a punch.
- **Wood first.** Bullets (a crater by the energy left against toughness) and blasts (the crater's cells
  thrown as chips and chunks of what was there, not cubes) follow on the same hit.

### Seen in game, to fix at the blast step

- A grenade's crater (10 Dec): far too big, and a perfect sphere with a stepped rim. A real one in soil
  leaves a shallow pit about a foot across; nearly all its harm is fragments. The crater wants to be small,
  ragged (reach varying cell to cell: the material's own flaws), and its fallout not laid in slabs.

## Steps

1. **The swing.** `chop` in sweeps.json (Kimodo, two prompts, two seeds), the best take made the default.
   The figure plays it as a strike when a felling tool is held; `cut::Chopping` sends the chop at the
   clip's hit frame.
2. **Chips.** `server/game/breaking/` (door `breaking.h`): `Hits` (one sent to the players near). Chops
   tell it each bite. `TOCLIENT_HIT`. Client `client/world/breaking/`: `Chips` (the pieces, their physics,
   their cap) and its drawing (one mesh of cubes a frame). Checked by a unit module (chips from a mask:
   how many, where, their colours; they come to rest on a floor) and the fell probe (a bite sends its hit).
3. Bullets break matter.
4. Chunks and collapse.
5. Blasts on the hit (and the grenade's crater above).

## Built

**Steps 1 and 2 (10 Dec):**
- `chop` swept (16 takes, all scored 0.98–1.00, in `assets/motion/chop/`); `level-s1-t3` the default until one's
  chosen in the Body tab. `figure::Strike::SWING` plays it (a punch where the catalogue has none); a held tool of
  a swung form (`HeldItem::swings`, a table: `axe`) swings again and again while the dig button's down. The
  chop's sent where the swing lands (`Chopping::landed`, the figure's hit), at what's pointed at then; the dig's
  own end no longer sends it. Only the local player's figure strikes from clicks: remote players see neither
  punches nor swings yet.
- `TOCLIENT_HIT` (protocol 118), `shared/game/breaking/hit` (the hit, its wire), `server/game/breaking/Hits`
  (told to players within 64 nodes; built before `fell`, handed to `Chops`), each bite told.
- Client `client/world/breaking/`: `Chips` (physics: gravity, drag, the map's sixteenths as walls, bounce 0.3,
  skid 0.6, rest under 0.35 m/s, lie 2–4.5 s, shrink 0.6 s; one a cell up to 300 a hit, eight merged past it;
  2000 at most, oldest first), `Looks` (a cell's texel: the side's on the node's outer shell, the top's within),
  `View` (one mesh of cubes a frame, lit where each is). `WorldView` owns it.
- Checked: `TestBreaking` 6/6 (the wire, a chip a cell, merging, thrown against the stroke, land-lie-go, the
  cap), the fell check 8/8, engine modules 107/107, `check:moves` 17/17. Not seen in game.
