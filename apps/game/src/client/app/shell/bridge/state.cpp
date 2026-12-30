// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/bridge/state.h"
#include "src/engine/runtime/sim/machines/piece/machine.h"
#include "src/client/world/objects/content_cao.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/client/world/player/hand.h"
#include "src/client/app/shell/bridge/items.h"
#include "src/client/app/shell/host/shell.h"
#include "src/client/app/shell/host/ui.h"
#include "src/client/world/session/client.h"
#include "src/client/views/game/camera.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/platform/base/convert_json.h"
#include "src/engine/runtime/state/objects/hud_element.h"
#include "src/engine/build/define/items/inventory.h"
#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "library/platform/trace/trace.h"
#include "src/client/world/player/body.h"
#include <cmath>

namespace shell {

void State::update(const HudView &view)
{
	TF_ZONE("UI: state"); // every section built and compared, each frame
	LocalPlayer *player = m_opts.client->getEnv().getLocalPlayer();
	// The player's object (and with it max HP/breath) arrives a moment after
	// the session starts; until then there is nothing true to report.
	if (!player || !player->getCAO())
		return;

	send("hud", hud(*player, view));
	const Hand &hand = m_opts.hand;
	Json::Value tools;
	tools["out"] = hand.out();
	if (hand.out()) {
		tools["tool"] = sculpt::KINDS[size_t(hand.tool())].id;
		tools["size"] = hand.size();
		tools["mirrored"] = hand.mirrored();
		tools["focused"] = view.focused;
		tools["cursor"] = view.cursor;
		tools["naming"] = view.naming;
		tools["brush"] = Hand::BRUSHES[size_t(hand.brush())].id; // the mode picked (Add acts as a part creating)
		tools["creating"] = hand.creating();
		tools["partJoint"] = piece::JOINTS[size_t(hand.partJoint())].id;
	}
	send("tools", tools);
	Json::Value library(Json::arrayValue);
	for (const std::string &name : m_opts.client->getBlueprints())
		library.append(name);
	send("library", library);
	send("player", this->player(*player));
	if (m_opts.client->getAtlas() && m_opts.client->getCamera()) {
		TF_ZONE("UI: state: map pose");
		if (std::optional<Json::Value> pose = mapPose(*player))
			send("mapPose", *pose);
	}
	send("hotbar", hotbar(*player));
	send("flight", flight());
	if ((!m_inventory || *m_inventory != player->inventory) && itemsReady(*player)) {
		TF_ZONE("UI: state: inventory");
		Json::Value inv = inventory(player->inventory);
		sendNewItems(); // before the inventory that references them
		send("inventory", inv);
		m_inventory.emplace(player->inventory);
	}
	storage();
}

void State::storage()
{
	// the station the server says is open, if it keeps slots of its own; else nothing
	const Json::Value &station = m_opts.ui.get("station");
	const Json::Value &at = station["at"];
	std::optional<v3s16> p;
	if (station.isObject() && station["kind"].asString() != "crafting" && at.isObject()) // a store's, an oven's (sprint 201)
		p = v3s16(at["x"].asInt(), at["y"].asInt(), at["z"].asInt());
	Inventory *inv = nullptr;
	if (p) {
		InventoryLocation loc;
		loc.setNodeMeta(*p);
		inv = m_opts.client->getInventory(loc);
	}
	if (!inv) {
		if (m_storage || !m_storage_sent)
			send("storage", Json::Value());
		m_storage.reset();
		m_storage_sent = true;
		return;
	}
	if (m_storage && m_storage->first == *p && !(m_storage->second != *inv))
		return;
	Json::Value out;
	out["at"] = at;
	out["lists"] = inventory(*inv);
	sendNewItems();
	send("storage", out);
	m_storage.emplace(*p, *inv);
	m_storage_sent = true;
}

void State::forget()
{
	m_sent.clear();
	m_sent_items.clear();
	m_inventory.reset();
	m_storage.reset();
	m_storage_sent = false;
	m_new_items = Json::objectValue;
}

Json::Value State::player(LocalPlayer &player) const
{
	const ObjectProperties &props = player.getCAO()->getProperties();
	Json::Value out;
	out["hp"] = player.hp;
	out["hpMax"] = props.hp_max;
	out["breath"] = player.getBreath();
	out["breathMax"] = props.breath_max;
	return out;
}

std::optional<Json::Value> State::mapPose(LocalPlayer &player) const
{
	const planet::Atlas &atlas = *m_opts.client->getAtlas();
	const v3f pos = player.getPosition() / BS;
	// The camera supplies the view vector directly. Its yaw convention is not
	// the same as the map's east-clockwise heading convention.
	const v3f view = m_opts.client->getCamera()->getDirection();
	const double flat_length = std::hypot(view.X, view.Z);
	const double yaw = player.getYaw() * M_PI / 180.0;
	const double dx = flat_length > 0.0001 ? view.X / flat_length : -std::sin(yaw);
	const double dz = flat_length > 0.0001 ? view.Z / flat_length : -std::cos(yaw);
	// where the player is on the planet, and a block ahead in their own grid
	// carried on (over a seam too)
	const planet::Atlas::Node node = planet::Atlas::moverNode(pos.X, pos.Y, pos.Z);
	const std::optional<terragen::Atlas::Vec> here = atlas.point(node, pos.X, pos.Y, pos.Z);
	const std::optional<terragen::Atlas::Vec> ahead = atlas.point(node, pos.X + dx, pos.Y, pos.Z + dz);
	if (!here || !ahead)
		return std::nullopt; // past the atlas's top: on no place of the planet
	const auto latitude = [](const terragen::Atlas::Vec &p) { return std::atan2(p.y, std::hypot(p.x, p.z)); };
	const auto longitude = [](const terragen::Atlas::Vec &p) { return std::atan2(p.z, p.x); };
	const double lat = latitude(*here), lon = longitude(*here);
	const double east = std::remainder(longitude(*ahead) - lon, 2 * M_PI) * std::cos(lat);
	const double north = latitude(*ahead) - lat;
	const double radius = atlas.body(*atlas.bodyAt(node)).params().radius; // it has a point: it's on a body's tile
	Json::Value out;
	out["u"] = lon / (2 * M_PI) + 0.5;
	out["v"] = 0.5 - lat / M_PI;
	out["heading"] = std::atan2(east, north) * 180.0 / M_PI;
	out["height"] = std::sqrt(here->x * here->x + here->y * here->y + here->z * here->z) - radius;
	return out;
}

Json::Value State::hud(LocalPlayer &player, const HudView &view) const
{
	// The server can hide parts of the HUD per player (hud_set_flags).
	Json::Value out;
	out["visible"] = view.visible;
	out["crosshair"] = view.crosshair;
	// (in steps of a thousandth: a sway too small to see isn't a message a frame)
	out["reticle"] = view.reticle ? Json::Value(std::round(*view.reticle * 1000) / 1000) : Json::Value();
	out["scope"] = view.scope ? Json::Value(*view.scope) : Json::Value();
	out["hotbar"] = (player.hud_flags & HUD_FLAG_HOTBAR_VISIBLE) != 0;
	out["health"] = (player.hud_flags & HUD_FLAG_HEALTHBAR_VISIBLE) != 0;
	out["breath"] = (player.hud_flags & HUD_FLAG_BREATHBAR_VISIBLE) != 0;
	return out;
}

Json::Value State::hotbar(LocalPlayer &player) const
{
	Json::Value out;
	out["size"] = player.getMaxHotbarItemcount();
	out["selected"] = player.getWieldIndex();
	return out;
}

// Till the items' pictures have arrived the inventory isn't sent (the page shows none rather than stacks it can't draw)
bool State::itemsReady(LocalPlayer &)
{
	return m_opts.items.ready();
}

Json::Value State::inventory(const Inventory &inventory)
{
	Json::Value lists(Json::objectValue);
	for (const InventoryList *list : inventory.getLists()) {
		Json::Value stacks(Json::arrayValue);
		for (u32 i = 0; i < list->getSize(); i++) {
			const ItemStack &stack = list->getItem(i);
			if (stack.empty()) {
				stacks.append(Json::nullValue);
				continue;
			}
			// The catalogue may have generated this icon before the player ever
			// held the item. Still send its metadata to the page once.
			if (m_sent_items.insert(stack.name).second)
				m_new_items[stack.name] = m_opts.items.describe(stack.name);
			Json::Value s;
			s["item"] = stack.name;
			s["count"] = stack.count;
			s["wear"] = stack.wear;
			// held in a form (sprint 197): the page draws it so, its description the stack's own
			const std::string form = stack.metadata.getString("form");
			s["form"] = form.empty() ? Json::Value() : Json::Value(form);
			stacks.append(s);
		}
		Json::Value l;
		l["width"] = list->getWidth();
		l["stacks"] = stacks;
		lists[list->getName()] = l;
	}
	return lists;
}

void State::sendNewItems()
{
	if (m_new_items.empty())
		return;
	Json::Value message;
	message["kind"] = "items";
	message["items"] = m_new_items;
	m_opts.shell.send(message);
	m_new_items = Json::objectValue;
}

void State::send(const char *section, const Json::Value &value)
{
	std::string encoded = fastWriteJson(value);
	std::string &last = m_sent[section];
	if (encoded == last)
		return;
	last = encoded;

	Json::Value message;
	message["kind"] = "state";
	message["section"] = section;
	message["value"] = value;
	m_opts.shell.send(message);
}

} // namespace shell

namespace shell {

Json::Value State::flight() const
{
	// rounded as it's shown, so it's sent when what's shown changes, not every frame
	const auto shown = [](double v, double to) { return std::round(v / to) * to; };
	const Body &body = m_opts.client->getBody();
	Json::Value out;
	const std::optional<float> cruise = body.cruise();
	out["flying"] = cruise.has_value();
	if (!cruise)
		return out;
	out["cruise"] = shown(*cruise, 1);
	if (const std::optional<orbit::Elements> e = body.orbit()) {
		out["speed"] = shown(e->speed, 1);
		out["altitude"] = shown(e->altitude, 1);
		out["bound"] = e->bound;
		out["apoapsis"] = e->bound ? Json::Value(shown(e->apoapsis, 10)) : Json::Value();
		out["periapsis"] = shown(e->periapsis, 10);
	} else {
		out["speed"] = out["altitude"] = out["apoapsis"] = out["periapsis"] = Json::Value();
		out["bound"] = true;
	}
	return out;
}

} // namespace shell
