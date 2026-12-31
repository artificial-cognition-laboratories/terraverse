// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/hands/hands.h"
#include "src/client/world/dig/timed.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/body.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/map/raycast.h"
#include <algorithm>
#include <cmath>

namespace headless {

namespace {

// Between one block dug and the next, s (Game::handleDigging): a share of how long it took, within these.
constexpr float REST_SHARE = 0.2f, REST_MOST = 0.3f, REST_AT_ONCE = 0.15f;
constexpr float PLACES_EVERY = 0.25f; // s, held down
constexpr float RAD = 0.01745329f;

LocalPlayer &playerOf(Client &client) { return *client.getEnv().getLocalPlayer(); }

} // namespace

Hands::Hands(Opts o) :
	m_client(o.client),
	m_firing(arms::Firing::Opts{ .client = &o.client, .ui = o.told }),
	m_casting(magic::Casting::Opts{ .client = &o.client, .ui = o.told })
{}

void Hands::step(float dt, float yaw, float pitch, const Pressed &pressed)
{
	LocalPlayer &player = playerOf(m_client);
	const Pressed was = std::exchange(m_was, pressed);
	ItemStack selected, hand;
	const ItemStack &tool = player.getWieldedItem(&selected, &hand);
	const v3f ahead(-std::sin(yaw * RAD) * std::cos(pitch * RAD), -std::sin(pitch * RAD), std::cos(yaw * RAD) * std::cos(pitch * RAD));
	m_at = look(tool, hand, ahead);
	m_client.getBody().punches.step(dt);
	m_rests = std::max(m_rests - dt, 0.f);
	if (m_gathering.step(dt, pressed.use))
		m_client.sendUiEvent("pick.gather", "{}");
	if (player.isDead())
		return letGo();

	// arms and spells have the dig button while they're held
	const arms::Sight::Aim aim{ .from = player.getEyePosition() / BS, .dir = ahead };
	if (pressed.reload && !was.reload)
		m_firing.reload();
	if (m_casting.update(dt, pressed.dig ? magic::Casting::Button::Down : magic::Casting::Button::Up, aim) ||
			m_firing.update(dt, pressed.dig ? arms::Firing::Button::Down : arms::Firing::Button::Up, aim))
		return letGo();

	if (m_digging && (!pressed.dig || m_at.type != POINTEDTHING_NODE || m_at.node_undersurface != m_digging->node_undersurface))
		letGo();
	if (pressed.dig) {
		if (m_at.type == POINTEDTHING_OBJECT) {
			punch(!was.dig, tool, hand);
		} else {
			// (a press at a block or the air throws a punch too, at the pace of one that lands: punches.h)
			(void)m_client.getBody().punches.ask(!was.dig, /* held */ false, tool.getToolCapabilities(m_client.idef(), &hand).full_punch_interval);
			if (m_at.type == POINTEDTHING_NODE && (m_digging || m_rests <= 0))
				dig(dt, selected, hand);
		}
	}
	m_placed += dt;
	if (pressed.place && (!was.place || (m_placed > PLACES_EVERY && m_at.type == POINTEDTHING_NODE)))
		place(selected);
	if (pressed.use && !was.use)
		use();
}

std::optional<float> Hands::digging() const
{
	return m_digging && m_takes > 0 ? std::optional<float>(std::min(m_dug / m_takes, 1.f)) : std::nullopt;
}

float Hands::reach() const
{
	ItemStack selected, hand;
	const ItemStack &tool = playerOf(m_client).getWieldedItem(&selected, &hand);
	return getToolRange(tool, hand, m_client.idef());
}

PointedThing Hands::toward(const v3f &place) const
{
	LocalPlayer &player = playerOf(m_client);
	ItemStack selected, hand;
	const ItemStack &tool = player.getWieldedItem(&selected, &hand);
	const v3f way = place - player.getEyePosition() / BS;
	return way.getLengthSQ() < 1e-6f ? PointedThing() : look(tool, hand, v3f(way).normalize());
}

PointedThing Hands::look(const ItemStack &tool, const ItemStack &hand, const v3f &ahead) const
{
	LocalPlayer &player = playerOf(m_client);
	const v3f eye = player.getEyePosition();
	const ItemDefinition &def = tool.getDefinition(m_client.idef());
	RaycastState ray(core::line3d<f32>(eye, eye + ahead * (getToolRange(tool, hand, m_client.idef()) * BS)), /* objects */ true, def.liquids_pointable, def.pointabilities);
	PointedThing at;
	do
		m_client.getEnv().continueRaycast(&ray, &at);
	while (at.type == POINTEDTHING_OBJECT && player.getCAO() && at.object_id == player.getCAO()->getId());
	return at;
}

void Hands::dig(float dt, const ItemStack &selected, const ItemStack &hand)
{
	const v3s16 p = m_at.node_undersurface;
	Map &map = m_client.getEnv().getMap();
	const MapNode node = map.getNode(p);
	const DigParams params = ::dig::timed(m_client, node, selected, hand).params;
	if (!m_digging) {
		m_client.interact(INTERACT_START_DIGGING, m_at);
		m_digging = m_at;
		m_dug = 0;
	}
	m_takes = params.diggable ? params.time : 0;
	if (!params.diggable)
		return; // (struck, and nothing comes of it)
	if (m_dug < params.time) {
		m_dug += dt;
		return;
	}
	const std::string &leaves = m_client.ndef()->get(node).node_dig_prediction;
	m_client.interact(INTERACT_DIGGING_COMPLETED, m_at);
	if (leaves == "air")
		m_client.removeNode(p); // (as the server will: it says so if it doesn't)
	m_digging.reset();
	m_rests = params.time > 0 ? std::min(params.time * REST_SHARE, REST_MOST) : REST_AT_ONCE;
}

void Hands::letGo()
{
	if (m_digging)
		m_client.interact(INTERACT_STOP_DIGGING, *m_digging);
	m_digging.reset();
}

void Hands::punch(bool pressed, const ItemStack &tool, const ItemStack &hand)
{
	auto *struck = dynamic_cast<GenericCAO *>(m_client.getEnv().getActiveObject(m_at.object_id));
	if (!struck || struck->getMachine())
		return;
	Punches &punches = m_client.getBody().punches;
	const float since = punches.since();
	if (!punches.ask(pressed, /* held */ true, tool.getToolCapabilities(m_client.idef(), &hand).full_punch_interval))
		return;
	const v3f way = (struck->getPosition() - playerOf(m_client).getPosition()).normalize();
	if (!struck->directReportPunch(way, &tool, &hand, since))
		m_client.interact(INTERACT_START_DIGGING, m_at);
}

void Hands::place(const ItemStack &selected)
{
	m_placed = 0;
	if (m_at.type == POINTEDTHING_NOTHING) {
		m_client.interact(INTERACT_ACTIVATE, m_at);
		return;
	}
	if (m_at.type == POINTEDTHING_NODE) {
		// never into itself: what a person's client won't ask for either (Game::nodePlacement)
		LocalPlayer &player = playerOf(m_client);
		const NodeDefManager &ndef = *m_client.ndef();
		content_t id;
		const std::string &puts = selected.getDefinition(m_client.idef()).node_placement_prediction;
		const v3s16 p = ndef.get(m_client.getEnv().getMap().getNode(m_at.node_undersurface)).buildable_to ? m_at.node_undersurface : m_at.node_abovesurface;
		const v3s16 from = p - player.getStandingNodePos();
		if (!puts.empty() && ndef.getId(puts, id) && ndef.get(id).walkable && from.X == 0 && from.Z == 0 && from.Y >= 1 && from.Y <= 2)
			return;
	}
	m_client.interact(INTERACT_PLACE, m_at); // (nothing's predicted: the server's answer is what's there)
}

void Hands::use()
{
	Perch &perch = m_client.getBody().perch;
	LocalPlayer &player = playerOf(m_client);
	Map &map = m_client.getEnv().getMap();
	const NodeDefManager &ndef = *m_client.ndef();
	if (m_at.type == POINTEDTHING_OBJECT)
		m_client.interact(INTERACT_PLACE, m_at); // what's dropped is taken
	else if (perch.on())
		perch.rise(player, [&](v3s16 n) { return ndef.get(map.getNode(n)).walkable; });
	else {
		if (m_at.type == POINTEDTHING_NODE)
			perch.sit(ndef, map, m_at.node_undersurface, player); // (a seat or a bed; the server hears of a bed)
		m_client.interact(INTERACT_ACTIVATE, m_at);
	}
}

} // namespace headless
