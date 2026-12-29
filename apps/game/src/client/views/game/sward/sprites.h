// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/sward/atlas.h"
#include "src/client/views/game/sward/source.h"
#include "irr_ptr.h"
#include <memory>
#include <unordered_map>

class NearHeld;
class NodeDefManager;
namespace scene { struct SMesh; }

namespace sward {

/*
	The small plants' meshes (2026-12-23): each sprite's, from the atlas, as it's drawn at each detail, a block tall and
	1/√2 either side (the instance scales them). What stands on a stem is two quads crossed at ±45° near and in the
	middle ring; what opens out from its foot (its node's group `splay`, degrees: grasses, ferns, rosettes) is three
	leaning out, so it's a tuft from every side and from above, two of them in the middle ring. Further off, one quad
	turned to face the eye by the GPU (facing()). Made the first time a
	plant's asked for, and kept: there are a few hundred at most, each a few vertices.
*/
class Sprites : public Source
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		const Atlas &atlas;
		const NodeDefManager *ndef;
	};
	explicit Sprites(Opts o);
	~Sprites() override;

	std::array<scene::IMesh *, 3> meshes(u32 forest, u32 id, float away) override;
	const NearHeld *near(const scene::IMesh *mesh) const override;
	u64 generation() const override { return 0; } // (none's ever let go)
	u32 facing() const override { return 0b100; }

private:
	struct Made
	{
		std::array<irr_ptr<scene::SMesh>, 3> meshes; // by detail, finest first
		std::array<std::shared_ptr<const NearHeld>, 3> held;
	};
	Opts o;
	std::unordered_map<content_t, Made> m_made;
	std::unordered_map<const scene::IMesh *, const NearHeld *> m_near;
};

} // namespace sward
