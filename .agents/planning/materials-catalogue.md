# The base game's materials: what's there, what's missing

An audit (22 Dec) for sprint 192's next step: building out the bulk of the base game's materials, from elements
up to soils, peat, clays and glass. Lists are what the base game needs through the iron age, plus what the
geology must have to look right. The modern and space eras come later.

## The shape: three rungs

1. **Substance**: one chemical thing with real thermo data (`substances.json`). It melts, boils, reacts and
   dissolves.
2. **Mixture**: a named recipe of substances by mass (`rocks.json` today, the only table). A mixture is what a
   block *is*.
3. **Material**: a mixture plus structure: grain, fabric, inclusions (`materials.json`, painted by `look`).

What's wrong today:
- **Alloys, glass and wood are substances**: bronze, steel, cast iron, pewter, glass, wood and rubber. Reactions
  make and use them (bronze from copper and tin), so the ones made in a crucible stay substances. Modelling
  phase diagrams isn't worth it, and "realism serves play" agrees. Each gains a `makeup` note (Cu 0.88 Sn 0.12)
  so the wiki and the painter know what it is. `wood` alone gets split (see organics).
- **`rocks.json` is the only mixture table, and soils live elsewhere** (`assets/world/soils.json`, read by terragen).
  Rename it to `mixtures.json`, give each entry a `kind` (rock, sediment, soil, clay, organic, ceramic, binder,
  glass), and fold soils' parents into it. Rocks keep their weathering fields; other kinds get their own (a soil's
  organic matter and water, a clay's plasticity).
- **The painter only knows rock.** It needs a fabric for each other kind: loose (soil, sand, gravel: separate grains
  with dark gaps and crumbs), fibrous (wood, peat: fibres along a direction), fired (brick, terracotta: even, with
  grog specks), metal (cast or polished: smooth, with a sheen band), clear (glass, ice: see-through, which
  needs a transparent node).

## Elements: 20 of 118 have substances

Have: H, N, O, C, Na, Mg, Al, Si, S, Cl, K, Fe, Co, Cu, Zn, Ag, Sn, Au, Hg, Pb.

Missing, needed for the base game:
- **Ca, Ti, Cr, Mn, Ni, P**: the minerals and alloys below need them as metals (Ca and P as elements,
  for chemistry and the wiki).
- **Pt, W, Bi, Sb, As**: ore metals the geology places.
- **Li, B, U**: their ores exist in the crust (spodumene, borax, uraninite); for later eras, but the rocks
  should hold them now.
- **He, Ar, F**: gases. Argon is about 1% of air; fluorine, because fluorite and apatite hold it.

## Minerals: about 30, many more needed

Have: quartz (silica), feldspar, plagioclase, mica, kaolinite, pyroxene, olivine, calcite, dolomite, gypsum, salt,
the ores (hematite, magnetite, ilmenite, chalcopyrite, malachite, cassiterite, galena, sphalerite, cinnabar, pyrite,
apatite), and the gems.

Missing:
- **Rock-forming**: biotite (dark mica: why granite reads salt-and-pepper), muscovite (rename today's mica),
  hornblende (amphibole), serpentine, talc, chlorite, garnet in metamorphic rocks (have), aragonite (shells, coral).
- **Clays**: illite, smectite (montmorillonite: bentonite, swelling clay), with kaolinite. The difference between
  them is what makes ball clay, fire clay and earthenware clay.
- **Iron, the iron age's ores**: goethite and limonite (bog iron, the first iron ore), siderite.
- **Other ores**: bauxite (gibbsite: aluminium), chromite, pentlandite (nickel), stibnite (antimony), wolframite,
  uraninite, native copper (the first metal people found), spodumene, borax.
- **Evaporites**: sylvite (potash), anhydrite, borax, trona (natural soda: the soda for glass).
- **Others**: barite, fluorite (have), zircon, topaz, tourmaline, opal and chalcedony (chert, flint: silica that's
  barely crystalline).

## Rocks: 21, the families have gaps

- **Igneous**: have granite, basalt, andesite, anorthosite, obsidian, tuff, kimberlite. Missing: diorite, gabbro,
  peridotite (the mantle), rhyolite, pumice and scoria (they float or are full of holes), pegmatite (giant crystals:
  where gems and lithium are).
- **Metamorphic**: have gneiss, slate, marble, quartzite. Missing: schist (the emerald currently sits in slate
  standing in for it), phyllite, serpentinite, soapstone (carvable: early pots and moulds), hornfels.
- **Sedimentary**: have sandstone, shale, limestone, dolostone, coal, rock salt. Missing: conglomerate, siltstone,
  mudstone, chalk, chert/flint as rock, ironstone, travertine, evaporite beds, laterite and bauxite (tropical soils
  turned to rock).

## Sediments, soils and peat: the biggest hole

Today: dirt, sand and mud are all "silica" in `blocks.json`; soils are four parents (granitic, basaltic, limy,
shaly) with a sand/silt/clay point.

Needed:
- **Sands**: quartz, black (basalt or magnetite), shell and coral (carbonate), garnet, volcanic ash.
- **Silt and loess**: wind-laid, deep and fertile.
- **Clays as materials**: kaolin, ball clay, fire clay, bentonite, red (iron-rich) earthenware clay. The first
  pottery, and why some clays fire white.
- **Gravels, till and moraine** (what ice leaves), alluvium.
- **Soils by horizon**: topsoil (with humus), subsoil, and by climate (podzol, chernozem, laterite, desert soil,
  tundra soil): terragen already decides climate, so the soil follows.
- **Organic**: humus, peat (bogs: fuel and bog iron next to it), lignite as the step to coal, muck.
- **Others**: marl (clay and lime), caliche, tephra, permafrost, snow, firn and ice as materials.

## Organics: one substance, "wood", stands in for all of life

Needed as substances: cellulose, lignin, hemicellulose, starch, protein, fat or oil, resin, wax, humic matter,
collagen and hydroxyapatite (bone), chitin (later). Then as mixtures: wood (cellulose, lignin and water, each
species its own makeup), bark, leaves, peat, charcoal (from wood, by fire), bone, shell, fibre (flax, hemp).
Charcoal and coke are carbon with ash; tar and pitch come from wood heated without air.

## Made mixtures

- **Glass**: soda-lime (silica 72, soda 14, lime 10, magnesia 4), potash or forest glass (wood ash instead of soda:
  greenish), lead glass, glass coloured by its impurities (iron green, cobalt blue, manganese purple). Obsidian
  is the natural one.
- **Ceramics**: earthenware and terracotta, stoneware, porcelain, brick, firebrick. What each is depends on its
  clay and how hot it was fired: the reactions are kaolinite → metakaolin → mullite, which needs mullite as a
  substance.
- **Binders**: quicklime and slaked lime (have), lime mortar, gypsum plaster (needs bassanite), pozzolan (ash and
  lime: Roman concrete), later Portland cement (alite, belite) and concrete.
- **Metals**: bronze, brass, pewter, cast iron, steel, wrought iron and bloom (iron full of slag: the first iron),
  solder, electrum, sterling silver. Slag as a mixture: fayalite (FeSiO₄) and glass, needing wüstite (FeO) for
  bloomery chemistry.
- **Ash**: wood ash (potash and lime), the first alkali for glass and soap.

## The order I'd build it in

1. **Structure**: `mixtures.json` with kinds (rocks.json and soils folded in); a `makeup` on alloys and glass; wood split.
2. **Data**: elements and minerals above, each with its look, then the rocks, sediments, soils and organics.
   Most substances need only approximate thermo data, as the gems did; the ores and anything a reaction uses
   need real formation heats.
3. **Painter fabrics** for loose, fibrous, fired, metal and clear materials, each seen in the lab.
4. **The generator places them**: terragen's climate picks the soil and its horizons, its geology the rock and
   the ore, bogs make peat. TF bump.
