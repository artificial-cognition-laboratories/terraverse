# Sprint 173: the floragen lab

A dev window for finding plant species by eye. `bun dev:floragen` opens the second lab (sprint 172's
host): a plant drawn by the game's own mesh, its genes and its site, a row of small changes to step
through, and the same plant across sites and individuals. A favourite is saved into the checkout,
where Claude reads it. Asked for by Cody, 16 Dec 2026, after sprint 171 showed that free lineages
grow odd plants players can't learn (blends, strays, leaps), and that every plant needs a use.

**The direction it serves:** floragen authors a large set of known-good *species* (tight gene
ranges, a size class, a use row), and the generator places those instead of inventing lineages.
This sprint builds only the tool, and the first half of the flow: Cody favourites candidates,
Claude groups them into species next sprint.

**The measure:** Cody starts from a preset, steps through neighbours to a plant he likes, checks
it across five sites, favourites it with a note, and `library/life/flora/lab/candidates.json`
holds it, with a thumbnail, exactly regrowable.

## Decisions

- **A candidate is a whole lineage, not a seed.** A specimen is (lineage, site, life, individual):
  every field `flora::traits` and `flora::grown` read, written out, so it regrows exactly
  whatever the world's lineages later become. Genes by id, as decimals.
- **Sampling a preset is the library's.** `flora::sampled(preset, seed)`: a lineage drawn inside
  its preset's ranges, never blended and never strayed. The world's founders share its body
  (`founder` draws the same rolls in the same order, so no world changes: goldens unmoved).
- **The engine is the authority**, as in every lab. The bench (current specimen, locks, history,
  neighbours) lives in the engine; the page sends verbs and shows what came back.
- **Exploring:**
  - *Neighbours*: eight plants, each one to three unlocked genes moved a stride (a share of the
    gene's range, set on the page). Clicking one makes it current. *Back* undoes.
  - *Roll*: every unlocked gene drawn again, inside the preset's ranges or anywhere in the gene's.
  - *Locks* keep a gene through rolls and neighbours.
- **Spread:** the current plant at five sites (the wiki's places, chosen on the page) by three
  individuals. A site it can't live at says so.
- **Size classes are a table** (ground, bush, shrub, tree, any): each a height and a half-width.
  The main view draws the class's box round the foot, red when the plant grows past it.
- **Views are the lab's own**, not the wiki's `Scene` (which is a sandbox's): a small leaf that
  draws a quad mesh, a 1 m grid and a figure for scale in a rect, turned by the mouse. Thumbnails
  are views too, laid out by the page; the page's cells take the clicks.
- **Meshes grow on workers**, keyed by the specimen's hash: a tree takes tens of ms, and the
  window grows 24 at a time.
- **Favourites:** `library/life/flora/lab/candidates.json` and a 192 px thumbnail each in
  `lab/thumbs/`, cut from the main view before the page is drawn over it. A note, editable.
  Copy puts one candidate's JSON on the clipboard.
- **`Lab` draws itself.** The host's frame loop asks the lab to draw and offers it the mouse;
  the terragen lab draws its planet there, as the loop did.

## Steps

1. `flora::sampled`, with a test that the world's lineages are unchanged.
2. The lab module: specimen, bench, shelf, grower, view, door; `Lab` draws itself; `--lab floragen`.
3. The page: genes and site, main view, neighbours, spread, favourites; `bun dev:floragen`.
4. Checks: `TestFlora`, `TestLab`, typecheck and the UI build; the lab booted on a headless sway.

## Log

- **16 Dec, steps 1 to 4 built** (Claude, with Cody's go-ahead, "lets build this dev view out properly").
  - Step 1: `flora::sampled` and `flora::ranges`; the founder's draw split so a sample never blends or strays.
    A world's lineages are unchanged: 4 seeds × 600 lineages hashed the same with the old and new
    `lineages.cpp` built side by side. `TestFlora` 22/22 with the new `testSampledStayInTheirPreset`.
  - Step 2: `client/app/shell/lab/floragen/` (specimen, bench, shelf, grower, view, door and verbs); `Lab`
    now draws itself and takes the mouse (terragen's planet moved into its lab). Thumbnails draw once into
    textures of their own: two dozen trees' quads sent each frame would be most of a frame. `TestFloragenLab`
    6/6 (round trip to the bit, holds, neighbours, back, refusals, the shelf's file).
  - Step 3: the page (`interface/src/lab/floragen/`), `bun dev:floragen`.
  - Step 4: `bun check --changed` (17 modules, typecheck), `check:terragen` 43/43, `check:wiki` 71/71, the
    UI's build. Run on a headless sway (never the desktop) and screenshotted: the plant, its neighbours and
    spread draw; a favourite made by a one-off page timer (removed) wrote candidates.json and its thumbnail.
    **Not seen:** a person's clicks (the headless sway takes none). Cody's to try in the window.
- **16 Dec, Cody in the window:** trees were see-through, and the lab was killed at 13 GB (and `bun dev:floragen`
  wouldn't stop on Ctrl-C after).
  - See-through: `shell::Quads` wound its quads opposite to the game's plants (catalogue.cpp), so with back faces
    culled the far side's insides showed. Now wound as the game's; the wiki's flora page had it too.
  - 13 GB: leaves are laid on a grid finer than the grain asked, about length × width cells each; big leaves on
    a big plant (a Roll anywhere) at eighths came to 4.7 M quads, 10.9 GB and 514 s (measured). The grower now
    picks the finest grain under a million leaf cells (~180 MB) and draws nothing past it, saying so. Eight
    anywhere-rolls on a headless run: the engine peaked at 1.3 GB.
  - Ctrl-C: `dev.ts`'s lab watchers (sprint 172's) kept it alive once the engine was gone, and its SIGINT only
    stopped the engine. They're closed with it, and Ctrl-C with the engine gone exits.
- **16 Dec, a tree's foot** (Cody: trunks looked thinnest at the bottom; wanted taper, support roots, and roots
  that always meet the ground). Measured c001 first: its graph already tapers to the top; its girth (0.01 of its
  height, a quarter of the conifer's band) is what's thin, and its whorls of branch stubs bulk out the trunk above
  a bare foot. Built steps 1 and 2 of the plan agreed:
  - Genes (appended, `genes.h`): Flare and FlareUp (a stem thicker at the foot, falling away as a square to none
    at FlareUp; on stems only, not what grows off them); Roots, RootReach (past the stem's side), RootRise,
    RootGirth. Roots are grown last, off the first stem, by draws of their own (so the crown is the same with them
    or without): a quadratic curve from the stem through a bend to the ground, its bend out at its height when it
    leaves high (stilts) or down by the stem when low (buttresses), thinning to 35%. Axis level −1.
  - The tree presets' foot ranges are a table of their own (`presets.cpp`, FEET): conifer, broadleaf, flattop,
    column, weeping, giant (buttresses), palm and fan palm (a ball of roots).
  - **The world is unchanged**: TEMP(2026-12-16) a world's lineages keep the foot at its usual (no flare, no
    roots), descent picks only the genes before it, and only a footed plant splits its beams where it narrows
    (`Graph::narrows`), all to go at the batched TF bump. Checked: 1,200 lineages of two worlds and the plants of
    a quarter of them at three sites hash the same before and after; `TestFloraFoot` pins it.
  - Not yet: real ground under the foot (step 3, the lab's ground shapes) and the game's wiring (step 4).
- **16 Dec, painting a plant** (Cody: colours read binary). Each part was one flat colour, varied only by the
  plant's own shade. Now `derive/paint` paints each corner from its part's colour:
  - Flecks: each cell darker, as it is, or lighter by a hash of where it is (bark's taken four cells up at a time,
    so a stem's furrowed); a lighter leaf a touch warmer. A fleck is in the merge key (`shell::Laid::flecked`), so
    only at a quarter block or finer (FLECKS_FROM): +32% quads on c001 at eighths (9,642 → 12,748), the far looks
    unchanged.
  - Youth: leaves lighter and yellower toward the tips of the last level's axes (Quad::young, from the beam a
    quad's bone is). Twigs lighter than the trunk (Quad::thin). Moss up the foot to 0.9 blocks.
  - Drawn by the game's catalogue, the lab and the wiki alike; `shell::Quads` takes a colour a corner.
  - Only what's seen: no data, no world change. **Not in game yet:** a tree's trunk is the map's blocks (the
    catalogue draws a crown's thin wood only), one palette colour (`terra_flora.cpp`), so its furrows and moss
    show only on branches there; painting the map's wood is its own step.
  - `TestFloraPaint`. `derive/mesh.cpp` is over the file limit (~500 lines): it got one call into paint, nothing more.
- **16 Dec, ground** (Cody: show real voxel ground, at slopes and shapes; the grid isn't where the ground is). Step 3
  of the foot plan:
  - `flora::Ground` (grow/ground.h): each column's height round the foot, sixteenths. The grower grows to it: a
    stem stands on the lowest ground under its (flared) foot, at most FOOT_DROP (2 blocks) down, and is as much
    longer; nothing grows into the ground; each root ends on the ground where it reaches, arching out and falling
    to it over a drop. Flat is what plants grew on before, and grows the same (the world hash unchanged).
  - The lab's ground (`lab/floragen/ground`): shapes as a table (flat, slope, bank, cliff edge, ledge, beside a
    boulder, hollow, knoll, crevice) and how steep, part of a specimen (`ground` in candidates.json; one kept
    before reads flat), drawn as voxel ground round the plant: the site's grass (the wiki's soil colours, now
    `shell::Flora::soil`), soil a block under, rock below and where the shape is rock. The grid's gone; the
    figure stands on the ground; the frame takes in the drops. Picked in Site and life, "Stands on".
  - The figure's boxes were wound inside out (faunagen's session spotted it): fixed.
  - Tests: `TestFloraFoot` roots meet a cliff and a slope, stems stand down a slope; `TestFloragenLab` a
    specimen's ground round-trips.
  - Not yet: the generator handing its land in (step 4, with the TF bump).
- **16 Dec, fruit** (Cody: fruit shows as colour in the bush; we want to see fruits coming off things, then growth
  stages and picking). Agreed: fruit as a generator of its own, as leaves are; then ripening, then picking.
  Step 1, the form:
  - Genes (appended, `Fruit` group): FruitLong, FruitPear, FruitFlat, FruitCurve, FruitRibs, Bunch, FruitStalk,
    FruitCap, FruitBlush, Bear. The world's lineages keep them at their usual (a round fruit alone at its tips)
    until the TF bump, as the foot's (lineages.cpp: `Late`, was `Foot`); the lab draws them (presets: `fruit()`).
  - `fruit/`: a bunch laid as cells once: a body turned round its length (profile, pear, flat, curve, ribs), a
    stalk, a cap of sepals, its end blushed; a bunch round a stalk of its own. Small fruit drawn bigger, shape kept
    (at the world's sixteenths a real apple is two voxels): at least LEAST (5) sixteenths alone, 3 in a bunch.
  - Where it's borne: Bear 0 at its tips (as before), 1 along its twigs, 2 on its old wood (out on the bark); by
    draws of its own (`borne()`), so its crown's the same wherever it bears. `Graph::Bud::point` says where.
  - Drawn (`derive/fruits`): the bunch meshed once and placed at each bearing on the grid's cells, a quarter turn
    toward the way it hangs, riding its bone; at sixteenths whatever the leaves' grain, a quarter of the budget its
    share (coarser past it), the leaves in what's left; its blush in Quad::young (paint deepens it). The far view's
    voxels and Plant voxels lay the same cells. Harvest counts each bunch's fruit.
  - World unchanged (graph, buds and fruit hashed over 1,200 lineages); TestFlora's Plant-voxel golden moved: only the
    fruit's drawn shape. Tests: `TestFloraFruit` (forms, bearing, blush).
  - Next: ripening by the year (flower → green → ripe → gone, each bunch a little apart), then picking in game.
