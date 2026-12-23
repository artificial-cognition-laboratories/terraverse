// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/sprites.h"
#include "src/client/render/map/mesh/near_held.h"
#include "library/platform/trace/trace.h"
#include <CMeshBuffer.h>
#include <SMesh.h>

namespace sward {

namespace {

constexpr float HALF = 0.70710678f; // a crossed quad's half width, blocks: its cell's diagonal
constexpr float FACING_HALF = 0.6f; // the facing quad's: about as wide as the crossed pair looks from any side

irr_ptr<scene::SMesh> meshOf(const core::rectf &uv, std::initializer_list<float> turns, float half);

} // namespace

Sprites::Sprites(Opts o) :
	o(o)
{}

Sprites::~Sprites() = default;

std::array<scene::IMesh *, 3> Sprites::meshes(u32 forest, u32 id, float away)
{
	const content_t content = (content_t)id;
	auto it = m_made.find(content);
	if (it == m_made.end()) {
		Made made;
		if (const std::optional<core::rectf> uv = o.atlas.of(content)) {
			TF_ZONE("Herbs: a sprite's meshes");
			made.crossed = meshOf(*uv, { 45.f, -45.f }, HALF);
			made.facing = meshOf(*uv, { 0.f }, FACING_HALF);
			made.crossed_near = NearHeld::of(o.driver, *made.crossed, NearHeld::Coords::Kept);
			made.facing_near = NearHeld::of(o.driver, *made.facing, NearHeld::Coords::Kept);
			if (made.crossed_near)
				m_near[made.crossed.get()] = made.crossed_near.get();
			if (made.facing_near)
				m_near[made.facing.get()] = made.facing_near.get();
		}
		it = m_made.emplace(content, std::move(made)).first;
	}
	const Made &m = it->second;
	return { m.crossed.get(), m.crossed.get(), m.facing.get() };
}

const NearHeld *Sprites::near(const scene::IMesh *mesh) const
{
	const auto it = m_near.find(mesh);
	return it == m_near.end() ? nullptr : it->second;
}

namespace {

// Quads of the sprite at `uv`, each turned about up (degrees, as rotateXZBy turns), `half` either side, a block tall
irr_ptr<scene::SMesh> meshOf(const core::rectf &uv, std::initializer_list<float> turns, float half)
{
	auto buffer = make_irr<scene::SMeshBuffer>();
	for (const float turn : turns) {
		v3f corners[4] = { v3f(-half, 1, 0), v3f(half, 1, 0), v3f(half, 0, 0), v3f(-half, 0, 0) };
		const float u[4] = { uv.UpperLeftCorner.X, uv.LowerRightCorner.X, uv.LowerRightCorner.X, uv.UpperLeftCorner.X };
		const float v[4] = { uv.UpperLeftCorner.Y, uv.UpperLeftCorner.Y, uv.LowerRightCorner.Y, uv.LowerRightCorner.Y };
		video::S3DVertex vertices[4];
		for (int k = 0; k < 4; k++) {
			corners[k].rotateXZBy(turn);
			// (no normal, as a plant block's quads had: lit the same from every side, never by its face to the sun)
			vertices[k] = video::S3DVertex(corners[k], v3f(0), video::SColor(0xFFFFFFFF), v2f(u[k], v[k]));
		}
		const u16 indices[6] = { 0, 1, 2, 2, 3, 0 };
		buffer->append(vertices, 4, indices, 6);
	}
	buffer->recalculateBoundingBox();
	auto mesh = make_irr<scene::SMesh>();
	mesh->addMeshBuffer(buffer.get());
	mesh->recalculateBoundingBox();
	return mesh;
}

} // namespace

} // namespace sward
