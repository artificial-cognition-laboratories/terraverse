// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/platform/trace/trace.h"
#include "src/client/world/objects/creature.h"
#include "src/engine/runtime/game/creatures/specimen.h"
#include "src/engine/platform/base/constants.h"

#include <CMeshBuffer.h>
#include <IMeshSceneNode.h>
#include <ISceneManager.h>
#include <SMesh.h>
#include <matrix4.h>
#include <algorithm>
#include <cmath>

namespace {

constexpr float GRAIN = 1.0f / 16; // the world's: a creature too small to read in it is drawn finer (grainFor)
constexpr size_t MOST = 60000;     // vertices to a buffer: its indices are 16-bit
constexpr float SMOOTH = 10;       // 1/s: how quickly the speed it's drawn moving at follows its motion
constexpr float HURT_FOR = 0.35f;  // s: a hit's flash and flinch, at its fullest
constexpr float FLINCH = 0.12f;    // of its height: how far it drops and shrinks into a hit, at its fullest

constexpr float NEAR = 24;          // nodes: within it a creature's posed every frame
constexpr float SLOWEST = 0.2f;     // s: the longest between poses, far off (5 a second)
constexpr float MOST_OWED = 0.25f;  // s: the most it catches up in one pose (one long out of sight steps no further)

// A colour turned toward a hit's red by `k` (0–1).
video::SColor hurtColour(uint32_t c, float k);
// How often one `away` nodes off is posed: every frame near, then less often, to SLOWEST at 100 nodes and on.
float poseEvery(float away);
// Whether a creature `to` the camera's sight (BS), as big as `radius`, could be on screen: within its widest view.
bool inView(v3f to, v3f look, float fov, float radius);

} // namespace

CreatureVisual::CreatureVisual(Opts opts) :
	m_creature(creatures::specimen::creature(creatures::specimen::fromLine(opts.creature))),
	m_rig(fauna::rig(m_creature)),
	m_model(fauna::Model::Opts{ /* rig */ m_rig, /* coat */ m_creature.coat, /* grain */ fauna::grainFor(m_rig, GRAIN) }),
	m_walker(fauna::Walker::Opts{ /* rig */ m_rig }),
	m_parent(opts.parent),
	m_material(opts.material),
	m_white(opts.white),
	m_mesh(new scene::SMesh()),
	m_node(opts.smgr->addMeshSceneNode(m_mesh, opts.parent))
{
	m_node->grab();
	m_node->setAutomaticCulling(scene::EAC_OFF); // (its box moves with each pose)
}

CreatureVisual::~CreatureVisual()
{
	m_node->remove();
	m_node->drop();
	m_mesh->drop();
}

void CreatureVisual::strike(float seconds)
{
	m_blow = 0;
	m_blow_for = std::max(seconds, 0.05f);
}

void CreatureVisual::hurt(float share)
{
	// even a scratch reads; a blow that takes much of it, longer and harder
	m_hurt = std::clamp(0.5f + share * 2, m_hurt, 1.0f);
}

void CreatureVisual::step(const Step &step)
{
	if (step.dt <= 0)
		return;
	// posing costs (its gait, every cube again): one far off is posed less often, one out of sight not at all,
	// and when it is, it's posed for all the time since (a stale pose rides its object meanwhile)
	m_owed += step.dt;
	const float away = (step.at - step.eye).getLength();
	if (!inView(step.at - step.eye, step.look, step.fov, (m_rig.height + 1) * BS) || m_owed < poseEvery(away / BS))
		return;
	Step s = step;
	s.dt = std::min(m_owed, MOST_OWED);
	m_owed = 0;
	m_hurt = std::max(0.0f, m_hurt - s.dt / HURT_FOR);
	// (eased: the jolt is sharp, and it comes back up softly)
	const float hurt = m_hurt * m_hurt;
	// its bones are placed in the world, in nodes; drawn in its object's frame (turned, and less the camera's offset)
	const v3f at = s.at / BS;
	m_parent->updateAbsolutePosition();
	const core::matrix4 &parent = m_parent->getAbsoluteTransformation();
	core::matrix4 from_world, inverse;
	from_world.setScale(BS);
	from_world.setTranslation(parent.getTranslation() - s.at);
	parent.getInverse(inverse);
	// a hit's flinch: it ducks, drawn a little lower and smaller about its feet
	core::matrix4 flinch;
	flinch.setScale(1 - FLINCH * 0.5f * hurt);
	flinch.setTranslation(at * (FLINCH * 0.5f * hurt) - v3f(0, FLINCH * m_rig.height * hurt, 0));
	const core::matrix4 frame = inverse * from_world * flinch;
	const fauna::Ground ground = [&](float x, float z) { return s.ground(v3f(x * BS, s.at.Y, z * BS)); };

	// how fast it goes: from where it's drawn, frame to frame (the server's velocity comes late and in steps)
	if (m_was)
		m_moving += ((at - *m_was) / s.dt - m_moving) * std::min(1.0f, s.dt * SMOOTH);
	m_was = at;
	float strike = 0;
	if (m_blow >= 0) {
		m_blow += s.dt;
		strike = m_blow < m_blow_for ? std::max(m_blow / m_blow_for, 1e-3f) : 0;
		if (m_blow >= m_blow_for)
			m_blow = -1;
	}
	const fauna::Pose *posed;
	{
		TF_ZONE("Creature: gait");
		posed = &m_walker.step({ s.dt, at, s.heading, v3f(m_moving.X, 0, m_moving.Z), ground, strike });
	}
	const fauna::Pose &pose = *posed;
	const std::vector<fauna::Quad> quads = [&] {
		TF_ZONE("Creature: quads");
		return m_model.quads(pose);
	}();
	trace::count("Creature: quads a frame", double(quads.size()), trace::Fold::Sum);
	TF_ZONE("Creature: mesh fill");
	const size_t buffers = (quads.size() * 4 + MOST - 1) / MOST;
	if (m_mesh->getMeshBufferCount() < std::max<size_t>(buffers, 1)) {
		while (m_mesh->getMeshBufferCount() < std::max<size_t>(buffers, 1)) {
			auto *buf = new scene::SMeshBuffer();
			m_mesh->addMeshBuffer(buf);
			buf->drop();
		}
		m_node->setMesh(m_mesh); // (its materials, one a buffer, come again from the mesh's)
		dress();
	}
	for (u32 i = 0; i < m_mesh->getMeshBufferCount(); i++) {
		auto *buf = static_cast<scene::SMeshBuffer *>(m_mesh->getMeshBuffer(i));
		buf->Vertices->Data.clear();
		buf->Indices->Data.clear();
	}
	for (size_t q = 0; q < quads.size(); q++) {
		auto *buf = static_cast<scene::SMeshBuffer *>(m_mesh->getMeshBuffer(u32(q * 4 / MOST)));
		auto &vertices = buf->Vertices->Data;
		const u16 first = u16(vertices.size());
		// (turned as its corners are: the frame's move taken off)
		v3f normal = frame.transformVect(quads[q].corners[0] + quads[q].normal) - frame.transformVect(quads[q].corners[0]);
		normal.normalize();
		for (int k = 0; k < 4; k++) {
			v3f corner = quads[q].corners[k];
			frame.transformVect(corner);
			const uint32_t c = quads[q].colour[k];
			vertices.emplace_back(corner, normal, hurtColour(c, hurt), v2f(0, 0));
		}
		// (wound as shell::Quads draws them, and the game a plant)
		for (const u16 k : { 0, 1, 2, 2, 3, 0 })
			buf->Indices->Data.push_back(first + k);
	}
	for (u32 i = 0; i < m_mesh->getMeshBufferCount(); i++) {
		scene::IMeshBuffer *buf = m_mesh->getMeshBuffer(i);
		buf->setDirty();
		buf->recalculateBoundingBox();
	}
	m_mesh->recalculateBoundingBox();
}

void CreatureVisual::light(video::SColor colour)
{
	m_light = colour;
	m_node->forEachMaterial([&](video::SMaterial &mat) { mat.ColorParam = colour; });
}

scene::ISceneNode *CreatureVisual::node() const
{
	return m_node;
}

void CreatureVisual::dress()
{
	m_material(m_node);
	m_node->forEachMaterial([&](video::SMaterial &mat) {
		mat.setTexture(0, m_white);
		mat.ColorParam = m_light;
	});
}

namespace {

video::SColor hurtColour(uint32_t c, float k)
{
	const float r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
	return video::SColor(255, u32(r + (235 - r) * k), u32(g + (40 - g) * k * 0.85f), u32(b + (30 - b) * k * 0.85f));
}

float poseEvery(float away)
{
	return std::clamp((away - NEAR) / (100 - NEAR), 0.0f, 1.0f) * SLOWEST;
}

bool inView(v3f to, v3f look, float fov, float radius)
{
	const float away = to.getLength();
	if (away <= radius)
		return true;
	// the angle off its sight, against half its view widened by how much of it the creature covers
	const float off = std::acos(std::clamp(to.dotProduct(look) / away, -1.0f, 1.0f));
	return off <= fov / 2 + std::asin(std::min(radius / away, 1.0f));
}

} // namespace
