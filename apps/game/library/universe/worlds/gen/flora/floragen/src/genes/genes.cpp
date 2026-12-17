// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/genes/genes.h"
#include "library/universe/worlds/gen/flora/floragen/src/common/maths.h"

namespace flora {

// A gene's range in the plant space, and its usual value
const GeneInfo GENES[(int)Gene::Count] = {
	{ "woody", "Woody", "Stems", 0, ONE, 0, false },
	{ "fleshy", "Fleshy", "Stems", 0, ONE, 0, false },
	// (each gene's range covers every preset's: a lichen's height, a cane's and a barrel cactus's girth; a species is
	// read against it, sprint 176)
	{ "height", "Height (m)", "Stems", R(4), toFix(45), ONE, false },
	{ "low", "Height where it struggles", "Stems", R(5), ONE, R(30), false },
	{ "stems", "Stems from the foot", "Stems", ONE, toFix(40), ONE, true },
	{ "splay", "Stems splay", "Stems", 0, R(140), R(20), false },
	{ "girth", "Girth", "Stems", ratio(6, 1000), R(45), R(3), false },
	{ "taper", "Taper", "Stems", 0, ONE, R(60), false },
	{ "upright", "Upright … arching", "Stems", -ONE, ONE, R(60), false },
	{ "wander", "Crooked", "Stems", 0, ONE, R(15), false },
	{ "levels", "Branching levels", "Branches", 0, toFix(3), 0, true },
	{ "angle", "Branch angle", "Branches", R(10), R(160), R(70), false },
	{ "perNode", "Branches at a node", "Branches", ONE, toFix(6), ONE, true },
	{ "spiral", "Turn between nodes", "Branches", 0, HALF, R(38), false },
	{ "internode", "Node spacing", "Branches", R(2), HALF, R(12), false },
	{ "reach", "Branch length", "Branches", R(10), R(120), HALF, false },
	{ "crown", "Cone … umbrella", "Branches", -ONE, ONE, 0, false },
	{ "bare", "Bare trunk", "Branches", 0, R(90), 0, false },
	{ "rise", "Branches droop … rise", "Branches", -ONE, ONE, R(30), false },
	{ "leafy", "Leafy share", "Leaves", R(2), ONE, ONE, false },
	{ "leaves", "Leaves at a node", "Leaves", 0, toFix(12), ONE, true },
	{ "size", "Leaf length (m)", "Leaves", R(2), toFix(6), R(30), false },
	{ "stalk", "Leaf stalk", "Leaves", 0, toFix(2), R(20), false },
	{ "width", "Leaf width", "Leaves", R(2), R(120), R(40), false },
	{ "widest", "Widest at", "Leaves", R(10), R(90), R(40), false },
	{ "point", "Sharp … blunt tip", "Leaves", R(30), toFix(4), ONE, false },
	{ "heart", "Heart base", "Leaves", 0, ONE, 0, false },
	{ "teeth", "Toothed edge", "Leaves", 0, ONE, 0, false },
	{ "lobes", "Lobes", "Leaves", 0, toFix(8), 0, true },
	{ "cut", "Lobe depth", "Leaves", 0, R(90), 0, false },
	{ "splits", "Splits", "Leaves", 0, ONE, 0, false },
	{ "holes", "Holes", "Leaves", 0, ONE, 0, false },
	{ "compound", "Simple, feathered, fan", "Leaves", 0, toFix(2), 0, true },
	{ "leaflets", "Leaflets", "Leaves", toFix(3), toFix(40), toFix(9), true },
	{ "spread", "Leaf angle", "Leaves", 0, R(160), R(90), false },
	{ "droop", "Leaf droop", "Leaves", 0, R(250), R(30), false },
	{ "curl", "Rolled … cupped", "Leaves", -ONE, ONE, 0, false },
	{ "thick", "Leaf thickness", "Leaves", ONE, toFix(4), ONE, true },
	{ "variegate", "Patterned", "Leaves", 0, ONE, R(10), false },
	{ "terminal", "Leaves crowning each tip", "Leaves", 0, toFix(30), 0, true },
	{ "bloom", "Flowering", "Flowers", 0, ONE, 0, false },
	{ "head", "Flower size (m)", "Flowers", R(3), ONE, R(12), false },
	{ "raised", "Flower stalk (m)", "Flowers", 0, toFix(2), 0, false },
	{ "fruit", "Fruiting", "Fruit", 0, ONE, 0, false },
	{ "berry", "Fruit size (m)", "Fruit", R(4), R(60), R(10), false },
	{ "hang", "Hanging … held up", "Fruit", -ONE, ONE, -ONE, false },
	{ "spike", "Open spray … dense spike", "Grass heads", 0, ONE, HALF, false },
	{ "awns", "Awns (of the head)", "Grass heads", 0, toFix(3), 0, false },
	{ "flare", "Flare at the foot", "Stems", 0, toFix(4), 0, false },
	{ "flareUp", "Flare reaches up", "Stems", R(2), R(60), R(10), false },
	{ "roots", "Roots", "Roots", 0, toFix(16), 0, true },
	{ "rootReach", "Roots reach out", "Roots", R(2), R(60), R(10), false },
	{ "rootRise", "Roots leave the stem at", "Roots", 0, R(40), R(3), false },
	{ "rootGirth", "Root girth", "Roots", R(10), ONE, R(45), false },
	{ "fruitLong", "Fruit squat … long", "Fruit", R(50), toFix(4), ONE, false },
	{ "fruitPear", "Widest by the stalk … at the end", "Fruit", -ONE, ONE, 0, false },
	{ "fruitFlat", "Fruit flattened", "Fruit", 0, R(85), 0, false },
	{ "fruitCurve", "Fruit curves", "Fruit", 0, ONE, 0, false },
	{ "fruitRibs", "Fruit ribs", "Fruit", 0, toFix(10), 0, true },
	{ "bunch", "Fruits to a bunch", "Fruit", ONE, toFix(24), ONE, true },
	{ "fruitStalk", "Fruit stalk", "Fruit", 0, toFix(3), R(30), false },
	{ "fruitCap", "Fruit cap", "Fruit", 0, ONE, 0, false },
	{ "fruitBlush", "Fruit blush", "Fruit", 0, ONE, 0, false },
	{ "bear", "Borne at tips … on old wood", "Fruit", 0, toFix(2), 0, true },
};

} // namespace flora
