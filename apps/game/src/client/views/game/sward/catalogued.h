// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/sward/source.h"

namespace plants { class Catalogue; }

namespace sward {

// The grass's meshes: each grass's tuft, made by the plant catalogue at 16, 8 and 4 voxels a node
class Catalogued : public Source
{
public:
	struct Opts
	{
		plants::Catalogue &catalogue;
		float reach; // nodes: a grass with no tuft nearer is let go of
	};
	explicit Catalogued(Opts o) : o(o) {}
	std::array<scene::IMesh *, 3> meshes(u32 forest, u32 id, float away) override;
	const NearHeld *near(const scene::IMesh *mesh) const override;
	u64 generation() const override;

private:
	Opts o;
};

} // namespace sward
