// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/catalogued.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/engine/platform/base/constants.h"

namespace sward {

namespace {
const s32 GRAINS[3] = { 16, 8, 4 }; // each detail's voxels to a node, finest first
} // namespace

std::array<scene::IMesh *, 3> Catalogued::meshes(u32 forest, u32 id, float away)
{
	std::array<scene::IMesh *, 3> out{};
	if (away > o.reach + MAP_BLOCKSIZE)
		return out; // (unasked: the catalogue lets it go)
	for (int level = 0; level < 3; level++)
		out[level] = o.catalogue.get(forest, id, plants::Catalogue::Kind::Tuft, GRAINS[level], away);
	return out;
}

const NearHeld *Catalogued::near(const scene::IMesh *mesh) const
{
	return o.catalogue.near(mesh);
}

u64 Catalogued::generation() const
{
	return o.catalogue.generation();
}

} // namespace sward
