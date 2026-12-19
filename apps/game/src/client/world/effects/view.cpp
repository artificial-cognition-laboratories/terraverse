// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/effects/view.h"

#include "src/engine/render/effects/lights.h"
#include "src/engine/render/map/clientmap.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/player/figure.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/build/define/content/nodedef.h"
#include <ISceneManager.h>
#include <json/json.h>
#include <sstream>

namespace effects_view {

namespace {
constexpr float HALF = 0.5f; // the library's cells are the map's nodes, a half node over
v3f toFx(v3f nodes) { return nodes + v3f(HALF); }
} // namespace

View::View(Opts o) :
	scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr, -1),
	m_ndef(o.ndef),
	m_env(o.env),
	m_lights(o.lights),
	m_fx(effects::Effects::Opts{}),
	m_draw(EffectsDraw::Opts{ .driver = o.smgr->getVideoDriver(), .shaders = o.shaders, .scale = BS })
{
	setAutomaticCulling(scene::EAC_OFF);
}

void View::update(std::vector<effects_wire::Message> told, ClientMap &map, v3s16 offset, v3f eye, float dtime)
{
	m_offset = offset;
	for (const effects_wire::Message &m : told)
		take(m);
	for (auto it = m_moving.begin(); it != m_moving.end();) {
		Moving &mv = it->second;
		if (mv.object) {
			const std::optional<v3f> at = held(mv);
			if (!at) { // what held it is gone: what it threw lives on
				m_fx.stop(mv.id);
				it = m_moving.erase(it);
				continue;
			}
			m_fx.move(mv.id, toFx(*at), mv.dir);
		} else {
			mv.at += mv.velocity * dtime;
			m_fx.move(mv.id, toFx(mv.at), mv.dir);
		}
		++it;
	}
	const NodeDefManager *ndef = m_ndef;
	m_fx.step(dtime, [&map, ndef](int x, int y, int z) {
		bool valid;
		const MapNode n = map.getNode(v3s16(x, y, z), &valid);
		return valid && n.getContent() != CONTENT_IGNORE && ndef->get(n).walkable;
	});
	m_lights.set(m_fx.lights(), intToFloat(offset, 1) + v3f(HALF), BS, toFx(eye));
}

void View::take(const effects_wire::Message &m)
{
	std::visit([&](const auto &v) {
		using T = std::decay_t<decltype(v)>;
		if constexpr (std::is_same_v<T, effects_wire::Define>) {
			// the server read it when the world started: one it can't is a bug there, said here and played as nothing
			try {
				Json::Value json;
				std::istringstream is(v.json);
				is >> json;
				m_defs[v.name] = effects::bake(effects::read::effect(json, v.name));
			} catch (const std::exception &e) {
				errorstream << "effects: the server's " << v.name << " isn't one: " << e.what() << std::endl;
			}
		} else if constexpr (std::is_same_v<T, effects_wire::Play>) {
			const auto def = m_defs.find(v.name);
			if (def == m_defs.end()) {
				errorstream << "effects: the server played " << v.name << ", never defined" << std::endl;
				return;
			}
			Moving mv{ {}, v.at, v.dir, v.velocity, v.object };
			const v3f at = v.object ? held(mv).value_or(v3f(0)) : v.at;
			mv.id = m_fx.play({ .def = def->second, .at = toFx(at), .dir = v.dir, .seed = v.seed, .length = v.length });
			if (v.id)
				m_moving[v.id] = mv;
		} else if constexpr (std::is_same_v<T, effects_wire::Move>) {
			if (auto it = m_moving.find(v.id); it != m_moving.end())
				it->second = { it->second.id, v.at, v.dir, v.velocity, it->second.object };
		} else {
			if (auto it = m_moving.find(v.id); it != m_moving.end()) {
				m_fx.stop(it->second.id);
				m_moving.erase(it);
			}
		}
	}, m);
}

std::optional<v3f> View::held(const Moving &mv) const
{
	ClientActiveObject *obj = m_env.getActiveObject(mv.object);
	if (!obj)
		return std::nullopt;
	// a figure holding something: from that thing's far end, as its arm has it this frame (sprint 189: else
	// a fixed spot by its feet, which the arm never moved)
	if (auto *cao = dynamic_cast<GenericCAO *>(obj); cao && cao->figure())
		if (const std::optional<v3f> tip = cao->figure()->heldTip())
			return *tip / BS + intToFloat(m_offset, 1);
	// (turned with it about its up: its yaw)
	v3f off = mv.at;
	if (auto *cao = dynamic_cast<GenericCAO *>(obj)) {
		core::matrix4 turn;
		turn.setRotationDegrees(v3f(0, cao->getRotation().Y, 0));
		off = turn.rotateAndScaleVect(off);
	}
	return obj->getPosition() / BS + off;
}

void View::OnRegisterSceneNode()
{
	if (IsVisible && (!m_fx.glow().empty() || !m_fx.solid().empty()))
		SceneManager->registerNodeForRendering(this, scene::ESNRP_TRANSPARENT_EFFECT);
	ISceneNode::OnRegisterSceneNode();
}

void View::render()
{
	// the scene's zero is the camera offset; the library's a half node over
	m_draw.draw(m_fx, intToFloat(m_offset, 1) + v3f(HALF));
}

} // namespace effects_view
