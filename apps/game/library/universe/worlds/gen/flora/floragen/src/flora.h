// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

/*
	Flora: plants grown from where they stand (README.md,
	.agents/planning/sprint-113-flora.md). The door: callers include this
	and nothing behind it.

	A plant is lineage × site, and nothing about it is rolled freely:
	a lineage's genes (genes/) meet a site (site/) as traits; the grower
	(grow/) makes the plant's Graph from them; everything shown or placed
	is derived from that graph (derive/). The Forest (forest/) is which
	lineage stands where, and keeps what it's grown.

	Pure and fixed-point, as terragen: a plant decides the world, so the
	same seed grows the same plant on every machine.
*/
#include "library/universe/worlds/gen/flora/floragen/src/genes/genes.h"
#include "library/universe/worlds/gen/flora/floragen/src/genes/species.h"
#include "library/universe/worlds/gen/flora/floragen/src/site/site.h"
#include "library/universe/worlds/gen/flora/floragen/src/graph/graph.h"
#include "library/universe/worlds/gen/flora/floragen/src/grow/grow.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/voxels.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/beams.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/mesh.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/bones.h"
#include "library/universe/worlds/gen/flora/floragen/src/derive/tuft.h"
#include "library/universe/worlds/gen/flora/floragen/src/bend/bend.h"
#include "library/universe/worlds/gen/flora/floragen/src/forest/forest.h"
#include "library/universe/worlds/gen/flora/floragen/src/forest/forests.h"
