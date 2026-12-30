# Arc: tools, weapons and armour

Agreed with Cody, 28 Dec 2026. The base game's complete set of things held and worn, wide enough that the survival
playthrough can be built on it without needing much more. **Forms × materials, every number derived:** we draw about
twenty tool and weapon forms and a handful of armour constructions; what each is like in bronze, flint or titanium
follows from the material. Nothing implausible: a material only takes forms it could really be made into.

## Decided

- **Gems are edges, never whole blades.** Diamond, ruby, sapphire, emerald, garnet, topaz and tungsten carbide are set
  in a steel body: a diamond pickaxe is steel with diamond points. In armour, gem scales on steel.
- **Physical harm is three kinds:** cut, pierce and blunt. Without them mail, plate and maces are one number.
- **Five worn slots:** head, chest, legs, feet, and hands (new). The back (cloaks, packs, quivers) waits for carrying.
- **Gold is honestly bad:** heavy, soft, pretty.

## Materials

| Group | Materials |
|---|---|
| Found | wood, bone, stone, flint, obsidian |
| Metals (11) | copper, bronze, brass, wrought iron, steel, stainless steel, titanium, aluminium, silver, gold, platinum |
| Heavy, blunt heads only | cast iron, lead, tungsten |
| Set edges, on steel | tungsten carbide, diamond, ruby, sapphire, emerald, garnet, topaz |
| Cloth and hide | linen, wool, silk, leather, hardened leather, fur |
| Composite | aramid, ceramic |

What each property decides:

| Property | Decides |
|---|---|
| Hardness (Vickers) | what it digs, how long an edge lasts |
| Toughness | wearing slowly, or shattering |
| Density | how fast it swings, a blunt blow, how much armour slows |
| Strength | what armour stops |
| Conduction | warmth, burns |

## Forms: about 390 tools and weapons

- **Work (12):** axe, pickaxe, shovel, hoe, saw (these five built), hammer, chisel, knife, sickle, scythe, shears, tongs
- **Melee (9):** shortsword, longsword (built), dagger, greatsword, battleaxe, mace, warhammer, spear, halberd
- **Beside them:** bow, crossbow, arrows and bolts by head, three shields, fishing rod, fire striker, bucket

## Armour: about 49 suits of five pieces

| Construction | Materials | Good at |
|---|---|---|
| Padded | linen, wool, silk | warmth, blunt blows, light |
| Leather | leather, hardened leather, fur | cheap, quiet, mobile |
| Scale | wood, bone, the 11 metals, 6 gems on steel | all-round |
| Mail | the 11 metals | cuts; weak to blunt |
| Plate | the 11 metals | cuts and points; heavy, hot |
| Modern | aramid, ceramic | bullets |

## Sprints

1. **203, worked materials.** Real properties for each, form × material worked out, ingots and alloys, hides and what
   creatures give.
2. **204, tools.** The 12 work forms in every material that takes them, digging by hardness, wear, breaking, recipes.
   Done but for tongs, which wait for heat in the world (`sprint-204-tools.md`).
3. **205, armour.** The API (constructions, the hands slot), protection by kind of harm, drawn on the figure, weight
   and warmth. The base set is built, 49 suits; trim and special suits are left (`sprint-205-armour.md`).
4. **206, fighting.** The melee forms, shields, bows, and what the engine needs for them (below).

## What the engine needs for fighting (206, unless said)

- **Kinds of harm** (205): a blow carries cut, pierce and blunt, and armour turns each aside by its own share.
- **Critical hits:** a chance and a multiplier in a player's stats, rolled by the server where a blow is scaled
  (`stats::Table`), told to mods and to the client so it's seen and heard. An item may add to either.
- **Where it lands:** head, body or limb for a melee blow, as shots already know (`why.part`), so a helm matters.
- **Reach and arc by form:** a spear outreaches a sword; a greatsword's sweep strikes several.
- **Wind-up and stagger:** a heavy blow held and let go; a blunt one knocks its target off its stroke.
- **Block and parry:** a shield or a blade held up, spending its durability; a parry in time staggers who struck.
- **Knockback by momentum:** from the head's mass and speed, so a warhammer shoves and a dagger doesn't.
- **Bleeding, burning and chill as conditions:** one primitive (what, how strong, how long), used by blades, fire and
  frost alike, in place of each its own rule.
- **Stamina** is the one I'd playtest before keeping: swings and blocks spending it paces a fight, and can be tiresome.

## Owed outside the arc

- **Ores that never generate:** silver, zinc, nickel, chromite, platinum, tungsten and the gems have blocks but the
  generator places none (`mapgen_ore_*`: copper, tin, lead, gold, iron, magnetite, coal, salt, sulfur, ilmenite, kreep,
  flint). Until it does, a survival player can't make brass, stainless steel or a gem edge. Rides the next TF bump.
- **Titanium and aluminium have no way to be made** until there's electricity and chemistry: in creative only.
- **Silk** has no source.
