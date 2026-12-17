// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/floragen/src/genes/presets.h"
#include <stdexcept>

namespace flora {

namespace preset {

namespace {

constexpr fix D(double v) { return (fix)(v * 65536); } // (only ever a constant)
const std::vector<Row> ROWS = {
	// trees and bushes
	{ { "conifer", "Conifer", "Trees and bushes" }, { { Gene::Woody, ONE, ONE }, { Gene::Height, D(18), D(34) }, { Gene::Low, D(.12), D(.2) }, { Gene::Girth, D(.025), D(.035) },
		{ Gene::Taper, D(.8), D(.9) }, { Gene::Upright, ONE, ONE }, { Gene::Wander, 0, D(.15) }, { Gene::Levels, D(2), D(2) }, { Gene::Angle, D(1.2), D(1.45) }, { Gene::PerNode, D(3), D(5) },
		{ Gene::Spiral, D(.15), D(.3) }, { Gene::Internode, D(.06), D(.09) }, { Gene::Reach, D(.3), D(.45) }, { Gene::Crown, -ONE, D(-.7) }, { Gene::Bare, D(.05), D(.2) },
		{ Gene::Rise, D(-.3), D(.1) }, { Gene::Leafy, D(.7), D(.9) }, { Gene::Leaves, D(6), D(10) }, { Gene::Size, D(.08), D(.15) }, { Gene::Stalk, 0, 0 }, { Gene::Width, D(.1), D(.15) },
		{ Gene::Spread, D(.6), D(.9) }, { Gene::Droop, D(.1), D(.3) } },
		{ D(.04), D(.15) }, { D(.12), D(.25) }, { D(.2), D(.3) }, NEVER, false, true, { 0x2f5a44, 0x4a7a3a } },
	{ { "broadleaf", "Broadleaf", "Trees and bushes" }, { { Gene::Woody, ONE, ONE }, { Gene::Height, D(14), D(26) }, { Gene::Girth, D(.035), D(.05) }, { Gene::Upright, D(.7), D(.9) },
		{ Gene::Wander, D(.3), D(.5) }, { Gene::Levels, D(3), D(3) }, { Gene::Angle, D(.55), D(.9) }, { Gene::PerNode, D(1), D(2) }, { Gene::Spiral, D(.38), HALF }, { Gene::Internode, D(.1), D(.16) },
		{ Gene::Reach, D(.55), D(.7) }, { Gene::Crown, D(.1), D(.4) }, { Gene::Bare, D(.2), D(.35) }, { Gene::Rise, D(.2), D(.5) }, { Gene::Leafy, D(.45), D(.6) }, { Gene::Leaves, D(3), D(6) },
		{ Gene::Size, D(.25), D(.45) }, { Gene::Stalk, D(.1), D(.2) }, { Gene::Width, D(.4), D(.65) }, { Gene::Lobes, 0, D(4) }, { Gene::Cut, 0, D(.45) }, { Gene::Teeth, 0, D(.6) } },
		{ D(.25), D(.4) }, { D(.28), D(.4) }, { D(.25), D(.35) }, NEVER, false, false, { 0x4f8a35, 0x7ab04f } },
	{ { "flattop", "Flat-topped", "Trees and bushes" }, { { Gene::Woody, ONE, ONE }, { Gene::Height, D(7), D(13) }, { Gene::Girth, D(.035), D(.05) }, { Gene::Wander, D(.4), D(.7) },
		{ Gene::Levels, D(3), D(3) }, { Gene::Angle, D(.75), D(1.05) }, { Gene::PerNode, D(2), D(2) }, { Gene::Internode, D(.14), D(.2) }, { Gene::Reach, D(.6), D(.8) }, { Gene::Crown, D(.8), ONE },
		{ Gene::Bare, D(.45), D(.6) }, { Gene::Rise, D(.5), D(.8) }, { Gene::Leafy, D(.3), D(.45) }, { Gene::Leaves, D(4), D(7) }, { Gene::Size, D(.25), D(.4) }, { Gene::Compound, ONE, ONE },
		{ Gene::Leaflets, D(12), D(20) }, { Gene::Width, D(.3), D(.4) }, { Gene::Spread, D(1.2), D(1.5) } },
		{ D(.5), D(.65) }, { D(.1), D(.2) }, { D(.55), D(.7) }, NEVER, false, false, { 0x7a9a45, 0xa2ab4a } },
	{ { "column", "Columnar", "Trees and bushes" }, { { Gene::Woody, ONE, ONE }, { Gene::Height, D(16), D(28) }, { Gene::Girth, D(.025), D(.035) }, { Gene::Levels, D(2), D(2) },
		{ Gene::Angle, D(.2), D(.35) }, { Gene::PerNode, D(1), D(2) }, { Gene::Internode, D(.05), D(.08) }, { Gene::Reach, D(.2), D(.3) }, { Gene::Crown, D(-.2), D(.2) }, { Gene::Rise, D(.7), ONE },
		{ Gene::Bare, D(.05), D(.15) }, { Gene::Leafy, D(.6), D(.8) }, { Gene::Leaves, D(3), D(5) }, { Gene::Size, D(.15), D(.3) }, { Gene::Width, D(.3), D(.5) } },
		{ D(.35), D(.5) }, { D(.14), D(.26) }, { D(.45), D(.6) }, NEVER, false, false, { 0x3a6a48, 0x6f8f62 } },
	{ { "weeping", "Weeping", "Trees and bushes" }, { { Gene::Woody, ONE, ONE }, { Gene::Height, D(10), D(16) }, { Gene::Girth, D(.04), D(.05) }, { Gene::Wander, D(.3), D(.5) },
		{ Gene::Levels, D(3), D(3) }, { Gene::Angle, D(.5), D(.8) }, { Gene::PerNode, D(1), D(2) }, { Gene::Reach, D(.7), D(.9) }, { Gene::Rise, -ONE, D(-.6) }, { Gene::Bare, D(.2), D(.3) },
		{ Gene::Leafy, D(.7), D(.9) }, { Gene::Leaves, D(4), D(6) }, { Gene::Size, D(.2), D(.35) }, { Gene::Width, D(.12), D(.2) }, { Gene::Droop, D(.5), D(.9) } },
		{ D(.25), D(.4) }, { D(.55), D(.68) }, { D(.45), D(.6) }, NEVER, false, false, { 0x6a9a4a, 0x8ab860 } },
	{ { "giant", "Rainforest giant", "Trees and bushes" }, { { Gene::Woody, ONE, ONE }, { Gene::Height, D(30), D(45) }, { Gene::Girth, D(.03), D(.04) }, { Gene::Upright, ONE, ONE },
		{ Gene::Levels, D(3), D(3) }, { Gene::Angle, D(.9), D(1.2) }, { Gene::PerNode, D(2), D(3) }, { Gene::Internode, D(.08), D(.12) }, { Gene::Reach, D(.45), D(.6) }, { Gene::Crown, D(.6), D(.9) },
		{ Gene::Bare, D(.6), D(.75) }, { Gene::Rise, D(.2), D(.5) }, { Gene::Leafy, D(.35), D(.5) }, { Gene::Leaves, D(4), D(6) }, { Gene::Size, D(.4), D(.7) }, { Gene::Width, D(.35), D(.5) },
		{ Gene::Point, D(.5), D(.8) } },
		{ D(.6), D(.72) }, { D(.52), D(.64) }, { D(.15), D(.25) }, NEVER, false, true, { 0x2f7a2a, 0x4a9a2e } },
	{ { "shrub", "Shrub", "Trees and bushes" }, { { Gene::Woody, D(.9), ONE }, { Gene::Height, D(1), D(3) }, { Gene::Stems, D(3), D(7) }, { Gene::Splay, D(.4), D(.8) },
		{ Gene::Girth, D(.02), D(.03) }, { Gene::Wander, D(.4), D(.6) }, { Gene::Levels, D(2), D(2) }, { Gene::Angle, D(.6), D(.9) }, { Gene::Reach, D(.5), D(.7) }, { Gene::Leafy, D(.6), D(.8) },
		{ Gene::Leaves, D(2), D(4) }, { Gene::Size, D(.08), D(.25) }, { Gene::Width, D(.3), D(.6) }, { Gene::Bloom, 0, D(.6) } },
		{ D(.06), D(.3) }, { D(.05), D(.14) }, { D(.4), D(.6) }, NEVER, false, false, { 0x5a7f4a, 0x8a9a6a } },
	{ { "bamboo", "Cane grass", "Trees and bushes" }, { { Gene::Woody, D(.8), D(.8) }, { Gene::Height, D(8), D(15) }, { Gene::Stems, D(6), D(14) }, { Gene::Splay, D(.05), D(.15) },
		{ Gene::Girth, D(.006), D(.01) }, { Gene::Taper, D(.1), D(.2) }, { Gene::Upright, ONE, ONE }, { Gene::Levels, D(1), D(1) }, { Gene::Angle, D(.6), D(.8) }, { Gene::PerNode, D(2), D(3) },
		{ Gene::Internode, D(.06), D(.08) }, { Gene::Reach, D(.12), D(.2) }, { Gene::Bare, D(.4), D(.6) }, { Gene::Leafy, ONE, ONE }, { Gene::Leaves, D(3), D(5) }, { Gene::Size, D(.2), D(.3) },
		{ Gene::Width, D(.1), D(.14) }, { Gene::Droop, D(.4), D(.7) } },
		{ D(.45), D(.6) }, { D(.4), D(.55) }, { D(.4), D(.55) }, NEVER, false, true, { 0x5a9a3a, 0x8ab04a } },
	// palms and great leaves
	{ { "palm", "Feather palm", "Palms and great leaves" }, { { Gene::Woody, D(.6), D(.6) }, { Gene::Height, D(8), D(18) }, { Gene::Girth, D(.02), D(.03) }, { Gene::Taper, D(.1), D(.2) },
		{ Gene::Wander, D(.15), D(.3) }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Leaves, 0, 0 }, { Gene::Terminal, D(10), D(16) }, { Gene::Size, D(2), D(3) }, { Gene::Stalk, D(.15), D(.25) },
		{ Gene::Compound, ONE, ONE }, { Gene::Leaflets, D(24), D(36) }, { Gene::Width, D(.2), D(.3) }, { Gene::Spread, D(.7), D(1.1) }, { Gene::Droop, D(1), D(1.6) } },
		{ D(.68), D(.78) }, { D(.35), D(.5) }, { D(.45), D(.6) }, NEVER, false, true, { 0x4a9a3a, 0x7fae4a } },
	{ { "fanpalm", "Fan palm", "Palms and great leaves" }, { { Gene::Woody, D(.6), D(.6) }, { Gene::Height, D(5), D(12) }, { Gene::Girth, D(.025), D(.035) }, { Gene::Taper, 0, D(.1) },
		{ Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(12), D(20) }, { Gene::Size, D(.9), D(1.4) }, { Gene::Stalk, D(.8), D(1.2) }, { Gene::Compound, D(2), D(2) },
		{ Gene::Leaflets, D(18), D(30) }, { Gene::Width, D(.5), D(.75) }, { Gene::Spread, D(.6), D(1.2) }, { Gene::Droop, D(.3), D(.6) } },
		{ D(.6), D(.72) }, { D(.2), D(.4) }, { D(.5), D(.65) }, NEVER, false, true, { 0x4a8a5a, 0x7a9a6a } },
	{ { "banana", "Banana", "Palms and great leaves" }, { { Gene::Fleshy, D(.3), D(.3) }, { Gene::Height, D(2), D(4) }, { Gene::Girth, D(.05), D(.07) }, { Gene::Taper, D(.2), D(.3) },
		{ Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(6), D(10) }, { Gene::Size, D(1.8), D(2.6) }, { Gene::Stalk, D(.15), D(.25) }, { Gene::Width, D(.3), D(.4) },
		{ Gene::Widest, D(.45), D(.55) }, { Gene::Point, D(1.5), D(2.5) }, { Gene::Spread, D(.25), D(.6) }, { Gene::Droop, D(.7), D(1.2) }, { Gene::Splits, 0, D(.35) }, { Gene::Variegate, D(.05), D(.15) } },
		{ D(.6), D(.72) }, { D(.45), D(.6) }, { D(.3), D(.5) }, NEVER, false, true, { 0x4a9a3a, 0x7ab04a } },
	{ { "monstera", "Split-leaf", "Palms and great leaves" }, { { Gene::Woody, D(.1), D(.1) }, { Gene::Height, D(.5), D(1.5) }, { Gene::Stems, D(1), D(3) }, { Gene::Splay, D(.4), D(.7) },
		{ Gene::Girth, D(.03), D(.04) }, { Gene::Upright, 0, D(.3) }, { Gene::Wander, D(.3), D(.5) }, { Gene::Internode, D(.12), D(.18) }, { Gene::Leaves, D(1), D(1) }, { Gene::Size, D(.5), D(.9) },
		{ Gene::Stalk, D(1), D(1.5) }, { Gene::Width, D(.8), D(.95) }, { Gene::Widest, D(.3), D(.35) }, { Gene::Heart, D(.5), D(.8) }, { Gene::Splits, D(.5), D(.9) }, { Gene::Holes, D(.3), D(.7) },
		{ Gene::Spread, D(.5), D(.8) }, { Gene::Droop, D(.4), D(.8) } },
		{ D(.6), D(.72) }, { D(.5), D(.62) }, { D(.05), D(.15) }, NEVER, false, true, { 0x2f7a2a, 0x3f8a3a } },
	{ { "elephant", "Elephant ear", "Palms and great leaves" }, { { Gene::Height, D(.15), D(.3) }, { Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(3), D(6) },
		{ Gene::Size, D(.7), D(1.2) }, { Gene::Stalk, D(1), D(1.5) }, { Gene::Width, D(.7), D(.9) }, { Gene::Widest, D(.25), D(.3) }, { Gene::Heart, D(.8), ONE }, { Gene::Point, D(.6), D(.9) },
		{ Gene::Spread, D(.3), D(.6) }, { Gene::Droop, D(.3), D(.5) }, { Gene::Variegate, D(.1), D(.3) } },
		{ D(.6), D(.72) }, { D(.5), D(.62) }, { D(.08), D(.2) }, NEVER, false, true, { 0x3f8a3a, 0x5a9a4a } },
	{ { "prayer", "Patterned leaf", "Palms and great leaves" }, { { Gene::Height, D(.15), D(.3) }, { Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(6), D(12) },
		{ Gene::Size, D(.3), D(.55) }, { Gene::Stalk, D(.8), D(1.2) }, { Gene::Width, D(.4), D(.55) }, { Gene::Widest, D(.45), D(.55) }, { Gene::Variegate, D(.35), D(.6) }, { Gene::Spread, D(.3), D(.6) },
		{ Gene::Droop, D(.1), D(.3) }, { Gene::Curl, D(.1), D(.3) } },
		{ D(.6), D(.72) }, { D(.5), D(.62) }, { D(.04), D(.12) }, NEVER, false, true, { 0x2f6a3a, 0x4a7a3a } },
	// ferns, grasses, herbs
	{ { "fern", "Fern", "Ferns, grasses, herbs" }, { { Gene::Height, D(.08), D(.25) }, { Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(6), D(12) }, { Gene::Size, D(.6), D(1.4) },
		{ Gene::Stalk, D(.15), D(.35) }, { Gene::Compound, ONE, ONE }, { Gene::Leaflets, D(14), D(24) }, { Gene::Width, D(.25), D(.35) }, { Gene::Spread, D(.15), D(.5) }, { Gene::Droop, D(.6), ONE } },
		{ D(.15), D(.3) }, { D(.5), D(.62) }, { D(.05), D(.12) }, NEVER, false, true, { 0x3f8a3a, 0x5aa040 } },
	{ { "treefern", "Tree fern", "Ferns, grasses, herbs" }, { { Gene::Woody, D(.3), D(.3) }, { Gene::Height, D(2.5), D(5) }, { Gene::Girth, D(.04), D(.06) }, { Gene::Taper, 0, D(.1) },
		{ Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(10), D(16) }, { Gene::Size, D(1.2), D(2) }, { Gene::Stalk, D(.1), D(.2) }, { Gene::Compound, ONE, ONE },
		{ Gene::Leaflets, D(18), D(26) }, { Gene::Width, D(.3), D(.4) }, { Gene::Spread, D(.9), D(1.3) }, { Gene::Droop, D(.7), D(1) } },
		{ D(.35), D(.5) }, { D(.55), D(.65) }, { D(.1), D(.2) }, NEVER, false, true, { 0x3f8a3a, 0x5aa040 } },
	{ { "grass", "Tussock grass", "Ferns, grasses, herbs" }, { { Gene::Height, D(.05), D(.1) }, { Gene::Stems, D(14), D(30) }, { Gene::Splay, D(.2), D(.5) }, { Gene::Girth, D(.02), D(.03) },
		{ Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(1), D(1) }, { Gene::Size, D(.5), D(1.2) }, { Gene::Stalk, 0, 0 }, { Gene::Width, D(.03), D(.06) }, { Gene::Point, D(.4), D(.6) },
		{ Gene::Spread, D(.1), D(.3) }, { Gene::Droop, D(.6), D(1.2) }, { Gene::Bloom, D(.4), D(.8) }, { Gene::Head, D(.08), D(.15) }, { Gene::Raised, D(.5), D(1.2) } },
		{ D(.04), D(.2) }, { D(.12), D(.25) }, { D(.45), D(.6) }, NEVER, false, false, { 0x7a9a50, 0xa8b060 } },
	{ { "herb", "Flowering herb", "Ferns, grasses, herbs" }, { { Gene::Height, D(.3), D(.8) }, { Gene::Stems, D(1), D(4) }, { Gene::Splay, D(.2), D(.5) }, { Gene::Girth, D(.01), D(.02) },
		{ Gene::Levels, D(1), D(1) }, { Gene::Angle, D(.3), D(.6) }, { Gene::Reach, D(.4), D(.6) }, { Gene::Leaves, D(1), D(2) }, { Gene::Size, D(.06), D(.18) }, { Gene::Width, D(.2), D(.5) },
		{ Gene::Lobes, 0, D(3) }, { Gene::Cut, D(.2), D(.5) }, { Gene::Bloom, ONE, ONE }, { Gene::Head, D(.08), D(.25) } },
		{ D(.08), D(.3) }, { D(.25), D(.45) }, { D(.2), D(.5) }, NEVER, false, false, { 0x4a9a3a, 0x7ab04a } },
	// grasses (sprint 170): swards, not plants at a column. Height is the stand's, its heads' tops; Stems a tuft's
	// blades; Bloom the share of them that head; the head is Head long, Spike dense, Awns bristled, held as Hang says.
	// The cereals are grasses: a wheat a spike, a barley an awned spike, an oat an open spray of hanging spikelets.
	// The spiked and awned rot where the ground's always wet (their `sodden`), as wheat and barley do: dry country's.
	{ { "meadow", "Meadow grass", "Grasses" }, { { Gene::Height, D(.25), D(.7) }, { Gene::Stems, D(7), D(12) }, { Gene::Splay, D(.3), D(.6) },
		{ Gene::Width, D(.04), D(.08) }, { Gene::Droop, D(.5), D(1.1) }, { Gene::Bloom, D(.15), D(.4) }, { Gene::Head, D(.05), D(.12) },
		{ Gene::Spike, D(.2), D(.8) }, { Gene::Awns, 0, D(.3) }, { Gene::Hang, 0, D(.6) } },
		{ D(.08), D(.25) }, { D(.2), D(.35) }, { D(.35), D(.5) }, NEVER, false, false, { 0x5a9a3a, 0x8ab04a }, {}, true },
	{ { "spike", "Spike grass", "Grasses" }, { { Gene::Height, D(.7), D(1.2) }, { Gene::Stems, D(4), D(7) }, { Gene::Splay, D(.1), D(.25) },
		{ Gene::Width, D(.05), D(.09) }, { Gene::Droop, D(.25), D(.5) }, { Gene::Bloom, D(.5), D(.8) }, { Gene::Head, D(.07), D(.12) },
		{ Gene::Spike, D(.85), ONE }, { Gene::Awns, 0, D(.5) }, { Gene::Hang, D(.5), ONE } },
		{ D(.25), D(.4) }, { D(.1), D(.22) }, { D(.5), D(.65) }, D(.96), false, false, { 0x6a9a5a, 0x9aae50 }, {}, true },
	{ { "awned", "Awned grass", "Grasses" }, { { Gene::Height, D(.6), ONE }, { Gene::Stems, D(4), D(7) }, { Gene::Splay, D(.1), D(.3) },
		{ Gene::Width, D(.05), D(.09) }, { Gene::Droop, D(.3), D(.6) }, { Gene::Bloom, D(.5), D(.8) }, { Gene::Head, D(.06), D(.1) },
		{ Gene::Spike, D(.8), ONE }, { Gene::Awns, D(1.2), D(2.5) }, { Gene::Hang, D(-.4), D(.2) } },
		{ D(.15), D(.3) }, { D(.12), D(.25) }, { D(.5), D(.65) }, D(.98), false, false, { 0x6a9a5a, 0x8aa860 }, {}, true },
	{ { "panicle", "Panicle grass", "Grasses" }, { { Gene::Height, D(.7), D(1.3) }, { Gene::Stems, D(4), D(7) }, { Gene::Splay, D(.15), D(.3) },
		{ Gene::Width, D(.05), D(.09) }, { Gene::Droop, D(.3), D(.6) }, { Gene::Bloom, D(.45), D(.75) }, { Gene::Head, D(.15), D(.28) },
		{ Gene::Spike, 0, D(.25) }, { Gene::Awns, 0, D(.5) }, { Gene::Hang, -ONE, D(-.4) } },
		{ D(.12), D(.28) }, { D(.28), D(.42) }, { D(.45), D(.6) }, NEVER, false, false, { 0x5a9050, 0x7aa860 }, {}, true },
	{ { "reed", "Reed", "Grasses" }, { { Gene::Height, D(1.5), D(3) }, { Gene::Stems, D(3), D(5) }, { Gene::Splay, D(.05), D(.15) },
		{ Gene::Width, D(.05), D(.08) }, { Gene::Droop, D(.3), D(.6) }, { Gene::Bloom, D(.7), ONE }, { Gene::Head, D(.2), D(.35) },
		{ Gene::Spike, 0, D(.3) }, { Gene::Hang, D(-.3), D(.3) } },
		{ D(.15), D(.3) }, { D(.78), D(.84) }, { D(.5), D(.6) }, NEVER, false, false, { 0x5a8a4a, 0x7a9a50 }, {}, true, true },
	{ { "sedge", "Sedge", "Grasses" }, { { Gene::Height, D(.3), D(.7) }, { Gene::Stems, D(6), D(10) }, { Gene::Splay, D(.2), D(.4) },
		{ Gene::Width, D(.04), D(.07) }, { Gene::Droop, D(.2), D(.5) }, { Gene::Bloom, D(.4), D(.7) }, { Gene::Head, D(.03), D(.07) },
		{ Gene::Spike, D(.9), ONE }, { Gene::Hang, D(.4), ONE } },
		{ D(.05), D(.2) }, { D(.55), D(.7) }, { D(.3), D(.5) }, NEVER, false, false, { 0x3f6a44, 0x5a7a48 }, {}, true },
	// what stores water
	{ { "agave", "Spiked rosette", "Succulents" }, { { Gene::Fleshy, D(.8), D(.8) }, { Gene::Height, D(.05), D(.1) }, { Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) },
		{ Gene::Terminal, D(14), D(24) }, { Gene::Size, D(.6), D(1.2) }, { Gene::Stalk, 0, 0 }, { Gene::Width, D(.12), D(.18) }, { Gene::Point, D(.4), D(.6) }, { Gene::Thick, D(2), D(3) },
		{ Gene::Teeth, D(.4), D(.8) }, { Gene::Spread, D(.3), D(.7) }, { Gene::Droop, 0, D(.2) } },
		{ D(.5), D(.62) }, { 0, 0 }, { D(.65), D(.8) }, D(.6), true, true, { 0x5a9a7a, 0x8ab09a } },
	{ { "stonecrop", "Fleshy rosette", "Succulents" }, { { Gene::Fleshy, D(.8), D(.8) }, { Gene::Height, D(.05), D(.08) }, { Gene::Stems, D(1), D(5) }, { Gene::Splay, D(.6), ONE },
		{ Gene::Leaves, 0, 0 }, { Gene::Leafy, D(.02), D(.02) }, { Gene::Terminal, D(12), D(20) }, { Gene::Size, D(.1), D(.18) }, { Gene::Stalk, 0, 0 }, { Gene::Width, D(.45), D(.6) },
		{ Gene::Thick, D(2), D(2) }, { Gene::Spread, D(.6), ONE }, { Gene::Curl, D(.3), D(.6) }, { Gene::Bloom, D(.4), D(.8) }, { Gene::Raised, D(.1), D(.2) } },
		{ D(.3), D(.5) }, { 0, 0 }, { D(.6), D(.75) }, D(.6), true, true, { 0x6a9a7a, 0x9ab08a } },
	{ { "cactus", "Columnar cactus", "Succulents" }, { { Gene::Fleshy, ONE, ONE }, { Gene::Height, D(3), D(7) }, { Gene::Girth, D(.06), D(.09) }, { Gene::Taper, D(.05), D(.1) },
		{ Gene::Upright, ONE, ONE }, { Gene::Levels, D(1), D(1) }, { Gene::Angle, D(1.4), D(1.57) }, { Gene::Internode, D(.2), D(.3) }, { Gene::Reach, D(.3), D(.5) }, { Gene::Rise, ONE, ONE },
		{ Gene::Bare, D(.3), D(.4) }, { Gene::Leaves, 0, 0 }, { Gene::Bloom, D(.5), D(.8) }, { Gene::Head, D(.1), D(.15) } },
		{ D(.5), D(.62) }, { 0, 0 }, { D(.65), D(.8) }, D(.5), true, true, { 0x4f8a4a, 0x7a9a5a } },
	{ { "barrel", "Barrel cactus", "Succulents" }, { { Gene::Fleshy, ONE, ONE }, { Gene::Height, D(.5), D(1) }, { Gene::Girth, D(.35), D(.45) }, { Gene::Taper, 0, 0 }, { Gene::Upright, ONE, ONE },
		{ Gene::Leaves, 0, 0 }, { Gene::Bloom, D(.6), D(.9) }, { Gene::Head, D(.08), D(.12) } },
		{ D(.5), D(.62) }, { 0, 0 }, { D(.65), D(.8) }, D(.5), true, true, { 0x4f8a4a, 0x7a9a5a } },
	// covers
	{ { "moss", "Moss", "Covers" }, { { Gene::Height, D(.06), D(.25) } }, { D(.02), D(.08) }, { D(.6), D(.7) }, { D(.03), D(.08) }, NEVER, false, true, { 0x4a8a2a, 0x7ab03a },
		{ true, 0, 0 } },
	{ { "turf", "Turf", "Covers" }, { { Gene::Height, D(.1), D(.9) }, { Gene::Bloom, 0, D(.12) } }, { D(.04), D(.12) }, { D(.15), D(.28) }, { D(.3), D(.45) }, NEVER, false, false,
		{ 0x5a9a3a, 0x8ab04a }, { true, D(.9), 0 } },
	{ { "lichen", "Lichen", "Covers" }, { { Gene::Height, D(.04), D(.07) } }, { 0, D(.04) }, { D(.04), D(.15) }, { D(.4), D(.6) }, NEVER, false, true, { 0x9aa890, 0xc8c8b0 },
		{ true, 0, 0 } },
};

// Each tree's foot: how much its trunk flares, and its roots above the ground (by preset id; a row not here says nothing)
struct Foot
{
	const char *preset;
	std::vector<Range> genes;
};
const Foot FEET[] = {
	{ "conifer", { { Gene::Flare, D(.4), D(1.2) }, { Gene::FlareUp, D(.04), D(.12) }, { Gene::Roots, 0, D(4) }, { Gene::RootReach, D(.03), D(.07) },
		{ Gene::RootRise, 0, D(.02) }, { Gene::RootGirth, D(.3), D(.5) } } },
	{ "broadleaf", { { Gene::Flare, D(.6), D(1.6) }, { Gene::FlareUp, D(.05), D(.15) }, { Gene::Roots, D(3), D(6) }, { Gene::RootReach, D(.06), D(.12) },
		{ Gene::RootRise, D(.01), D(.04) }, { Gene::RootGirth, D(.35), D(.55) } } },
	{ "flattop", { { Gene::Flare, D(.3), D(1) }, { Gene::FlareUp, D(.05), D(.12) }, { Gene::Roots, 0, D(4) }, { Gene::RootReach, D(.05), D(.1) },
		{ Gene::RootRise, 0, D(.03) }, { Gene::RootGirth, D(.3), D(.5) } } },
	{ "column", { { Gene::Flare, D(.2), D(.6) }, { Gene::FlareUp, D(.03), D(.08) }, { Gene::Roots, 0, D(3) }, { Gene::RootReach, D(.03), D(.06) },
		{ Gene::RootRise, 0, D(.02) }, { Gene::RootGirth, D(.3), D(.45) } } },
	{ "weeping", { { Gene::Flare, D(.5), D(1.2) }, { Gene::FlareUp, D(.05), D(.12) }, { Gene::Roots, D(2), D(5) }, { Gene::RootReach, D(.06), D(.12) },
		{ Gene::RootRise, D(.01), D(.04) }, { Gene::RootGirth, D(.35), D(.5) } } },
	// buttresses
	{ "giant", { { Gene::Flare, D(.5), D(1.2) }, { Gene::FlareUp, D(.04), D(.1) }, { Gene::Roots, D(4), D(8) }, { Gene::RootReach, D(.06), D(.12) },
		{ Gene::RootRise, D(.03), D(.08) }, { Gene::RootGirth, D(.4), D(.6) } } },
	// a palm's ball of roots
	{ "palm", { { Gene::Flare, D(.3), D(.8) }, { Gene::FlareUp, D(.02), D(.06) }, { Gene::Roots, D(6), D(12) }, { Gene::RootReach, D(.02), D(.05) },
		{ Gene::RootRise, D(.01), D(.03) }, { Gene::RootGirth, D(.15), D(.25) } } },
	{ "fanpalm", { { Gene::Flare, D(.3), D(.8) }, { Gene::FlareUp, D(.02), D(.06) }, { Gene::Roots, D(6), D(12) }, { Gene::RootReach, D(.02), D(.05) },
		{ Gene::RootRise, D(.01), D(.03) }, { Gene::RootGirth, D(.15), D(.25) } } },
};

// Every kind's fruit's form, as the lab draws it (a row may come to say its own): any shape, mostly one alone or a
// few, mostly at its tips
const std::vector<Range> FORMS = { { Gene::FruitLong, D(.6), D(2.5) }, { Gene::FruitPear, D(-.6), D(.8) }, { Gene::FruitFlat, 0, D(.6) },
	{ Gene::FruitCurve, 0, D(.5) }, { Gene::FruitRibs, 0, D(4) }, { Gene::Bunch, D(1), D(8) }, { Gene::FruitStalk, D(.1), D(1.5) },
	{ Gene::FruitCap, 0, D(.8) }, { Gene::FruitBlush, 0, D(.7) }, { Gene::Bear, 0, D(1.4) } };

} // namespace

const std::vector<Range> &fruit(int row)
{
	if (row < 0 || row >= (int)rows().size())
		throw std::out_of_range("flora::preset::fruit: no row " + std::to_string(row));
	return FORMS;
}

const std::vector<Range> &foot(int row)
{
	static const std::vector<Range> none;
	const char *id = rows().at(row).preset.id;
	for (const Foot &f : FEET)
		if (std::string(f.preset) == id)
			return f.genes;
	return none;
}

const std::vector<Row> &rows()
{
	return ROWS;
}

} // namespace preset

const std::vector<Preset> &presets()
{
	static const std::vector<Preset> out = [] {
		std::vector<Preset> list;
		for (const preset::Row &r : preset::rows())
			list.push_back(r.preset);
		return list;
	}();
	return out;
}

std::vector<GeneRange> ranges(int preset)
{
	if (preset < 0 || preset >= (int)preset::rows().size())
		throw std::out_of_range("flora::ranges: no preset " + std::to_string(preset));
	std::vector<GeneRange> out;
	for (const preset::Range &r : preset::rows()[preset].genes)
		out.push_back({ r.gene, r.lo, r.hi });
	for (const preset::Range &r : preset::foot(preset))
		out.push_back({ r.gene, r.lo, r.hi });
	for (const preset::Range &r : preset::fruit(preset))
		out.push_back({ r.gene, r.lo, r.hi });
	return out;
}

} // namespace flora
