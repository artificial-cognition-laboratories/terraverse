// navigate's door: the only header included from outside the library.
//
//   Reader r; r.box(...); r.hull(...);            a map block's ground, as the physics meets it, into cells
//   Memory memory; Sight sight; sight.look(...)   what a body has seen of it, kept as it was last seen
//   plan::route(memory.window(from), ask)         a way over that, or as near as it gets
//   Journey journey; journey.step(state)          walked: the keys a player would press, and how it ended
//   works::way(window, ask, may)                  a way made by digging and building, and the first of it to do
//
// Threads: none. A Memory's window is immutable, so a route is planned on another thread than sees.
// Lengths are nodes (a metre); heights inside a cell, and a body's feet, are sixteenths; y is up, as the engine's.
#pragma once

#include "library/universe/entities/navigate/src/cell.h"
#include "library/universe/entities/navigate/src/far.h"
#include "library/universe/entities/navigate/src/journey.h"
#include "library/universe/entities/navigate/src/memory.h"
#include "library/universe/entities/navigate/src/moves.h"
#include "library/universe/entities/navigate/src/plan.h"
#include "library/universe/entities/navigate/src/reader.h"
#include "library/universe/entities/navigate/src/sight.h"
#include "library/universe/entities/navigate/src/walker.h"
#include "library/universe/entities/navigate/src/works.h"
