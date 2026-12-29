// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/sprites.h"
#include "src/client/render/map/mesh/near_held.h"
#include "src/engine/build/define/content/nodedef.h"
#include "library/platform/trace/trace.h"
#include <CMeshBuffer.h>
#include <SMesh.h>
#include <cmath>
#include <vector>

namespace sward {

namespace {

constexpr float HALF = 0.70710678f; // a crossed quad's half width, blocks: its cell's diagonal
constexpr float FACING_HALF = 0.6f; // the facing quad's: about as wide as the crossed pair looks from any side

// A quad of a sprite's mesh: turned about up (degrees, as rotateXZBy turns), its top so far out of its own plane, its
// picture the other way round
struct Quad
{
	float turn;
	float lean = 0;
	bool mirrored = false;
};
irr_ptr<scene::SMesh> meshOf(const core::rectf &uv, const std::vector<Quad> &quads, float half);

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
		if (const std::optional<Atlas::Sprite> sprite = o.atlas.of(content)) {
			TF_ZONE("Herbs: a sprite's meshes");
			const int splay = itemgroup_get(o.ndef->get(content).groups, "splay");
			std::array<std::vector<Quad>, 3> quads{ { { { 45 }, { -45 } }, { { 45 }, { -45 } }, { { 0 } } } };
			if (splay > 0) {
				// (its height over its half width in the mesh's units, a block tall and HALF wide: so it leans so far as drawn)
				const float lean = std::tan(splay * core::DEGTORAD) * sprite->tall * 2 * HALF;
				quads[0] = { { 0, lean }, { 120, lean, true }, { 240, lean } };
				quads[1] = { { 0, lean }, { 120, lean, true } };
			}
			for (size_t l = 0; l < quads.size(); l++) {
				// (a middle ring's the near's own, where they're drawn alike)
				if (l == 1 && splay <= 0) {
					made.meshes[1] = made.meshes[0];
					made.held[1] = made.held[0];
					continue;
				}
				made.meshes[l] = meshOf(sprite->uv, quads[l], l == 2 && splay <= 0 ? FACING_HALF : HALF);
				made.held[l] = NearHeld::of(o.driver, *made.meshes[l], NearHeld::Coords::Kept);
				if (made.held[l])
					m_near[made.meshes[l].get()] = made.held[l].get();
			}
		}
		it = m_made.emplace(content, std::move(made)).first;
	}
	const Made &m = it->second;
	return { m.meshes[0].get(), m.meshes[1].get(), m.meshes[2].get() };
}

const NearHeld *Sprites::near(const scene::IMesh *mesh) const
{
	const auto it = m_near.find(mesh);
	return it == m_near.end() ? nullptr : it->second;
}

namespace {

// The sprite at `uv` on each quad, `half` either side, a block tall
irr_ptr<scene::SMesh> meshOf(const core::rectf &uv, const std::vector<Quad> &quads, float half)
{
	auto buffer = make_irr<scene::SMeshBuffer>();
	for (const Quad &q : quads) {
		v3f corners[4] = { v3f(-half, 1, q.lean), v3f(half, 1, q.lean), v3f(half, 0, 0), v3f(-half, 0, 0) };
		const float left = q.mirrored ? uv.LowerRightCorner.X : uv.UpperLeftCorner.X, right = q.mirrored ? uv.UpperLeftCorner.X : uv.LowerRightCorner.X;
		const float u[4] = { left, right, right, left };
		const float v[4] = { uv.UpperLeftCorner.Y, uv.UpperLeftCorner.Y, uv.LowerRightCorner.Y, uv.LowerRightCorner.Y };
		video::S3DVertex vertices[4];
		for (int k = 0; k < 4; k++) {
			corners[k].rotateXZBy(q.turn);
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
