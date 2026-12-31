// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/figure.h"

#include "src/client/render/items/grip.h"
#include "src/client/render/items/held.h"
#include "src/client/render/mesh/mesh.h"
#include "src/client/world/player/carried.h"
#include <SMesh.h>
#include "src/engine/build/define/items/worn.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>
#include <cmath>
#include <IAnimatedMesh.h>
#include <IMeshSceneNode.h>
#include <ISceneManager.h>

namespace {

constexpr float S = figure::FIGURE_SCALE;

video::SColor dyed(figure::BoneColour c) { const figure::Dye d = figure::dye(c); return video::SColor(255, d.r, d.g, d.b); }
const video::SColor SKIN = dyed(figure::BoneColour::SKIN), SHIRT = dyed(figure::BoneColour::SHIRT), TROUSERS = dyed(figure::BoneColour::TROUSERS);

video::SColor opaque(u32 rgb) { return video::SColor(0xFF000000 | rgb); }

// A bone hanging `length` from its joint, wide as given
v3f hangingSize(float length, float wide) { return v3f(wide, length + figure::BONE_OVERLAP, wide); }
v3f hangingCentre(float length) { return v3f(0, (figure::BONE_OVERLAP - length) / 2, 0); }

// The hand a thing is held in: its right (x +, as the figure faces +z)
constexpr int RIGHT = 0;
// A held thing's size against its true one: a figure isn't quite a person's size, and a tool
// at a full metre swamps it
constexpr float HELD_SIZE = 0.75f;
const float CARRY_SIN = std::sin(40.f * core::DEGTORAD), CARRY_COS = std::cos(40.f * core::DEGTORAD);
// A held thing in the hand's frame, from where it's gripped: its haft out of the fist ahead
// (+z, as the arm hangs), its edge back toward the wrist (+y): as a tool's held at rest, and
// raised overhead it comes down edge first. A turn, so faces stay wound outward
v3f inHand(v3f p, const grip::Grip &g)
{
	const v3f q = p - g.at;
	const v3f across = g.along.crossProduct(g.edge);
	const v3f h(-q.dotProduct(across), q.dotProduct(g.edge), q.dotProduct(g.along));
	// carried: the haft tipped down from level, the head hanging ahead of the knee
	// TEMP(2026-11-29): one angle for every pose, until the clips hold things themselves
	return v3f(h.X, h.Y * CARRY_COS - h.Z * CARRY_SIN, h.Y * CARRY_SIN + h.Z * CARRY_COS);
}
v3f turnedInHand(v3f n, const grip::Grip &g)
{
	return inHand(n + g.at, g);
}
// A held mesh's point farthest from the fist (its zero): a staff's or a wand's tip, a torch's flame
v3f farthest(const scene::SMesh &mesh)
{
	v3f far(0, 0, 0);
	for (u32 i = 0; i < mesh.getMeshBufferCount(); i++) {
		const scene::IMeshBuffer *buf = mesh.getMeshBuffer(i);
		const auto *v = static_cast<const video::S3DVertex *>(buf->getVertices());
		for (u32 j = 0; j < buf->getVertexCount(); j++)
			if (v[j].Pos.getLengthSQ() > far.getLengthSQ())
				far = v[j].Pos;
	}
	return far;
}

} // namespace

Figure::Figure(scene::ISceneManager *smgr, scene::ISceneNode *parent, video::ITexture *white,
		const std::function<void(scene::ISceneNode *)> &material, const figure::Library &motion) :
	m_smgr(smgr), m_white(white), m_material(material), m_posing(motion)
{
	using namespace figure;
	m_root = smgr->addEmptySceneNode(parent);
	m_root->grab();
	// the chest turns at the waist; the head and arms go with it. The legs hang
	// from the root, not the hips: where a foot goes is worked out from there.
	m_lower = smgr->addEmptySceneNode(m_root);
	m_hips = limb(m_lower, v3f(0, HIP_HEIGHT, 0), v3f(0.48f, HIPS_TALL, 0.23f), v3f(0, HIPS_TALL / 2, 0), TROUSERS);
	m_chest = limb(m_hips.pivot, v3f(0, HIPS_TALL, 0), v3f(0.5f, CHEST_TALL + 0.02f, BONE_WIDE), v3f(0, CHEST_TALL / 2, 0), SHIRT);
	m_head = limb(m_chest.pivot, v3f(0, CHEST_TALL, 0), v3f(HEAD_SIZE), v3f(0, HEAD_SIZE / 2, 0), SKIN);
	for (int side : { 0, 1 }) {
		const float x = side ? -1.f : 1.f;
		m_thighs[side] = limb(m_lower, v3f(HIP_WIDE * x, HIP_HEIGHT, 0), hangingSize(THIGH, BONE_WIDE), hangingCentre(THIGH), TROUSERS);
		m_shins[side] = limb(m_thighs[side].pivot, v3f(0, -THIGH, 0), hangingSize(SHIN, BONE_NARROW), hangingCentre(SHIN), TROUSERS);
		m_upper_arms[side] = limb(m_chest.pivot, v3f(SHOULDER_OUT * x, SHOULDER_UP, 0), hangingSize(UPPER_ARM, BONE_WIDE), hangingCentre(UPPER_ARM), SHIRT);
		m_forearms[side] = limb(m_upper_arms[side].pivot, v3f(0, -UPPER_ARM, 0), hangingSize(FOREARM, BONE_NARROW), hangingCentre(FOREARM), SHIRT);
		m_hands[side] = limb(m_forearms[side].pivot, v3f(0, -FOREARM, 0), v3f(BONE_WIDE, HAND_LONG, BONE_WIDE), v3f(0, -HAND_LONG / 2, 0), SKIN);
	}
}

Figure::~Figure()
{
	m_carried.reset(); // it takes its own nodes down, which go with the root
	m_root->remove(); // its limbs with it
	m_root->drop();
}

Figure::Limb Figure::limb(scene::ISceneNode *parent, v3f joint, v3f size, v3f centre, video::SColor colour)
{
	scene::ISceneNode *pivot = m_smgr->addEmptySceneNode(parent);
	pivot->setPosition(joint * S * BS);
	scene::IAnimatedMesh *mesh = createCubeMesh(size * S * BS);
	setMeshColor(mesh, colour);
	scene::IMeshSceneNode *box = m_smgr->addMeshSceneNode(mesh, pivot);
	mesh->drop();
	box->setPosition(centre * S * BS);
	m_material(box);
	box->forEachMaterial([this](video::SMaterial &mat) { mat.setTexture(0, m_white); });
	m_boxes.push_back(box);
	return { .pivot = pivot, .box = box, .dye = colour };
}

void Figure::pose(float dtime, v3f velocity, float pitch, bool airborne, figure::Stance stance, float turned, std::optional<float> face, float tilt, const figure::Contacts &contacts, const Ground &ground, const Clear &clear)
{
	using namespace figure;
	if (dtime <= 0)
		return;
	const Bones posed = m_posing.pose(dtime, velocity, pitch, airborne, stance, turned, face, tilt, contacts, ground, clear);
	Bones b = posed;
	if (m_carried) {
		// a gun brought up: its arms on it, it along the view
		constexpr float RAISES = 7; // a second: down the sights in about a sixth of one
		m_sights += ((m_sights_wanted == Sights::DOWN ? 1.f : 0.f) - m_sights) * std::min(1.f, RAISES * dtime);
		const figure::Aimed a = figure::aim(posed, m_carried->step(dtime, pitch, m_sights));
		b = a.bones;
		m_carried->place(a.gun, v3f(0, m_lift, 0));
	}
	else {
		constexpr float RAISES = 16; // a second: a guard's up almost as it's asked, or it'd parry nothing
		m_guard += ((m_guarding ? 1.f : 0.f) - m_guard) * std::min(1.f, RAISES * dtime);
		if (m_guard > 0.01f)
			b = figure::guard(posed, m_guard, pitch);
	}
	const auto put = [](const Limb &limb, const BonePlace &at) {
		limb.pivot->setPosition(at.at * BS);
		limb.pivot->setRotation(at.turn);
	};
	m_lower->setPosition((b.lower.at + v3f(0, m_lift, 0)) * BS);
	m_lower->setRotation(b.lower.turn);
	put(m_hips, b.hips);
	put(m_chest, b.chest);
	put(m_head, b.head);
	for (int side : { 0, 1 }) {
		put(m_thighs[side], b.thigh[side]);
		put(m_shins[side], b.shin[side]);
		put(m_upper_arms[side], b.upper[side]);
		put(m_forearms[side], b.fore[side]);
		put(m_hands[side], b.hand[side]);
	}
}

void Figure::light(video::SColor colour)
{
	m_light = colour;
	for (scene::IMeshSceneNode *box : m_boxes)
		box->forEachMaterial([&](video::SMaterial &mat) { mat.ColorParam = colour; });
	if (m_carried)
		m_carried->light(colour);
}

void Figure::hold(const voxels::Voxels *thing, const moving::Works *works)
{
	if (m_held) {
		m_boxes.erase(std::find(m_boxes.begin(), m_boxes.end(), m_held));
		m_held->remove();
		m_held = nullptr;
	}
	m_carried.reset();
	m_sights = 0;
	if (!thing)
		return;
	if (thing->handles() && thing->handles()->carry != voxels::Carry::HAND) {
		m_carried = std::make_unique<Carried>(Carried::Opts{ .smgr = *m_smgr, .parent = m_root, .white = m_white, .material = m_material,
				.whole = *thing, .works = works ? *works : moving::Works{} });
		m_carried->light(m_light);
		return;
	}
	scene::SMesh *mesh = held::mesh(*thing, m_white);
	const grip::Grip g = grip::of(*thing);
	for (u32 i = 0; i < mesh->getMeshBufferCount(); i++) {
		scene::IMeshBuffer *buf = mesh->getMeshBuffer(i);
		auto *v = static_cast<video::S3DVertex *>(buf->getVertices());
		for (u32 j = 0; j < buf->getVertexCount(); j++) {
			v[j].Pos = inHand(v[j].Pos, g) * HELD_SIZE * BS;   // a metre is BS
			v[j].Normal = turnedInHand(v[j].Normal, g);
		}
		buf->recalculateBoundingBox();
	}
	mesh->recalculateBoundingBox();
	m_held_tip = farthest(*mesh);
	m_held = m_smgr->addMeshSceneNode(mesh, m_hands[RIGHT].pivot);
	mesh->drop();
	m_held->setPosition(v3f(0, -figure::HAND_LONG / 2, 0) * S * BS);   // in the fist
	dress(m_held);
}

void Figure::dress(scene::IMeshSceneNode *node)
{
	m_material(node);
	node->forEachMaterial([this](video::SMaterial &mat) { mat.setTexture(0, m_white); mat.ColorParam = m_light; });
	m_boxes.push_back(node); // lit with the rest, from now and from the light it's put on in
}

void Figure::wear(const std::vector<const worn::Piece *> &pieces)
{
	for (scene::IMeshSceneNode *node : m_worn) {
		m_boxes.erase(std::find(m_boxes.begin(), m_boxes.end(), node));
		node->remove();
	}
	m_worn.clear();
	for (u8 bone = 0; bone < worn::BONES.size(); bone++)
		for (const int side : { 0, 1 }) {
			const Limb &limb = boneOf(bone, side);
			setMeshColor(limb.box->getMesh(), limb.dye);
		}
	for (const worn::Piece *piece : pieces)
		for (const int side : { 0, 1 }) {
			if (side == 0 && !piece->paired())
				continue;
			const Limb &on = boneOf(piece->bone, side);
			if (piece->under)
				setMeshColor(on.box->getMesh(), opaque(*piece->under));
			scene::SMesh *mesh = held::worn(*piece, side, m_white);
			scene::IMeshSceneNode *node = m_smgr->addMeshSceneNode(mesh, on.pivot);
			mesh->drop();
			dress(node);
			node->setVisible(on.box->isVisible()); // (put on in first person: a helm with its head hidden)
			m_worn.push_back(node);
		}
}

Figure::Limb &Figure::boneOf(u8 bone, int side)
{
	// (worn::BONES' order)
	Limb *const limbs[] = { &m_head, &m_chest, &m_hips, &m_upper_arms[side], &m_forearms[side], &m_hands[side], &m_thighs[side], &m_shins[side] };
	static_assert(std::size(limbs) == worn::BONES.size());
	return *limbs[bone];
}

void Figure::scoped(bool is)
{
	m_lower->setVisible(!is);
	if (m_carried)
		m_carried->show(!is);
}

std::optional<v3f> Figure::heldTip() const
{
	if (m_carried)
		return m_carried->muzzle();
	if (!m_held)
		return std::nullopt;
	v3f at = m_held_tip;
	m_held->getAbsoluteTransformation().transformVect(at);
	return at;
}

v3f Figure::headAt() const
{
	return m_head.box->getAbsolutePosition();
}

void Figure::hideHead(bool hide)
{
	m_head.box->setVisible(!hide);
	for (scene::IMeshSceneNode *node : m_worn)
		if (node->getParent() == m_head.pivot)
			node->setVisible(!hide);
}
