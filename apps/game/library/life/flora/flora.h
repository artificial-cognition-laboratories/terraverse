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
#include "library/life/flora/genes/genes.h"
#include "library/life/flora/genes/species.h"
#include "library/life/flora/site/site.h"
#include "library/life/flora/graph/graph.h"
#include "library/life/flora/grow/grow.h"
#include "library/life/flora/derive/voxels.h"
#include "library/life/flora/derive/beams.h"
#include "library/life/flora/derive/mesh.h"
#include "library/life/flora/derive/bones.h"
#include "library/life/flora/derive/tuft.h"
#include "library/life/flora/bend/bend.h"
#include "library/life/flora/forest/forest.h"
#include "library/life/flora/forest/forests.h"
