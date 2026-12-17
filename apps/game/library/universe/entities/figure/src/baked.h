// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/src/catalogue.h"
#include <string>

/*
	The motion store baked (sprint 158): its JSON (assets/motion, a file a clip: what `bun sweep:motion` writes and
	the motion tools read) read once, when the game's staged, into one binary file beside it, motion.bin, which is
	all the game reads. Read from its JSON at every launch, the store was 0.76 s before the menu showed: 3.2 MB,
	each number through jsoncpp and a stream's float parser. The bake is the catalogue's own values, as they're
	held, so reading it back is a copy.
	Its head says the version it was baked by and the shape it was baked for (joints, phases): a bake from another
	build is refused, saying to stage again, never read as something it isn't. Little-endian, as every machine the
	game runs on is.
*/
namespace figure::baked {

constexpr const char *FILE = "motion.bin";

// The catalogue as a bake's bytes.
std::string bytes(const Catalogue &c);
// A bake's bytes read back (`where` names it in errors). Throws CatalogueError.
Catalogue read(const std::string &bytes, const std::string &where);

// The store at `dir` (its JSON) baked into dir/motion.bin. Throws CatalogueError.
void bake(const std::string &dir);
// `c` written as dir/motion.bin, replacing it (the motion debugger, a variant discarded). Throws CatalogueError.
void write(const Catalogue &c, const std::string &dir);
// The bake at `dir`. Throws CatalogueError: not there, or from another build.
Catalogue open(const std::string &dir);

} // namespace figure::baked
