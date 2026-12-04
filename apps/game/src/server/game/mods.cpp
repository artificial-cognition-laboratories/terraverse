// Terraverse: what TypeScript mods declare, registered beside the engine's own (sprint 119).
// See registry.h.
#include "src/server/game/registry.h"

#include "src/shared/base/config.h"
#if CHECK_CLIENT_BUILD()
#include "src/client/render/map/mesh/node_visuals.h" // ~NodeVisuals, as ContentFeatures moves
#endif

#include "src/server/game/defs.h"
#include "src/shared/base/exceptions.h"
#include "src/server/world/run/rules/matter.h"
#include "library/matter/matter/matter.h"
#include "src/server/app/server.h"
#include "src/server/app/mods/sidecar/sidecar.h"
#include <algorithm>
#include <stdexcept>

namespace {

void block(Server *server, const sidecar::Content::Block &b);
void item(Server *server, const sidecar::Content::Item &i);
parts::Part part(Server *server, const sidecar::Content::Item &i);

} // namespace

void registerModContent(Server *server, const sidecar::Content &content)
{
	for (const sidecar::Content::Block &b : content.blocks)
		block(server, b);
	for (const sidecar::Content::Item &i : content.items)
		item(server, i);
}

namespace {

void block(Server *server, const sidecar::Content::Block &b)
{
	const matter::Matter &table = serverMatter(server).table;
	const matter::Substance *substance = nullptr;
	for (const matter::Substance &s : table.substances())
		if (s.id == b.matter)
			substance = &s;
	Json::Value def;
	def["description"] = b.description;
	Json::Value tiles(Json::arrayValue);
	for (const std::string &t : b.tiles)
		tiles.append(t);
	def["tiles"] = tiles;
	// what you can see through is drawn as glass (a rock, of no one substance, isn't)
	if (substance && substance->transparent) {
		def["drawtype"] = "glasslike";
		def["use_texture_alpha"] = "blend";
		def["paramtype"] = "light";
		def["sunlight_propagates"] = true;
	}
	// TEMP(2026-11-18): every block digs like stone until its matter decides how
	def["groups"]["cracky"] = 3;
	def["_matter"]["matter"] = b.matter;
	def["_matter"]["share"] = b.share;
	if (server->getItemDefManager()->isKnown(b.name))
		throw BaseException("TypeScript mods: " + b.name + " is already a block or item");
	addBlock(server, b.name, def);
}

// A craft item: its icon in the inventory. In the hand, its voxels when a mod gave it a shape
// (sprint 132); else, the engine's way, the icon extruded into a thick sprite.
void item(Server *server, const sidecar::Content::Item &i)
{
	if (server->getItemDefManager()->isKnown(i.name))
		throw BaseException("TypeScript mods: " + i.name + " is already a block or item");
	Json::Value def;
	def["description"] = i.description;
	def["inventory_image"] = i.icon;
	if (i.tool)
		def["type"] = "tool";   // one to a stack
	// a machine, or a part bigger than a person carries, is held as its picture
	constexpr u16 HAND = 24; // sixteenths
	const bool big = i.design && i.voxels && std::any_of(i.voxels->size().begin(), i.voxels->size().end(), [](u16 s) { return s > HAND; });
	if (i.design && !i.part)
		def["groups"]["creative_vehicles"] = 1;
	if (!i.voxels || big)
		def["wield_image"] = i.icon;   // a wield image is drawn before anything else: none when there are voxels
	try {
		ItemDefinition d = defs::item(i.name, def);
		// (a machine's voxels are only how terra draws it: what's placed is its parts')
		if (i.part || !i.design)
			d.voxels = i.voxels;
		if (i.part)
			d.part = part(server, i);
		else if (i.design)
			d.stack_max = 1; // a machine: one to a slot
		server->getWritableItemDefManager()->registerItem(d);
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("TypeScript mods: ") + e.what());
	}
}

// What it's made of, as matter's table has it.
parts::Part part(Server *server, const sidecar::Content::Item &i)
{
	parts::Part out;
	if (!i.voxels || i.part->matter.size() != i.voxels->palette().size())
		throw BaseException("TypeScript mods: " + i.name + ": a part says what each of its colours is made of");
	out.mass = i.part->mass;
	out.engine = i.part->engine;
	out.seat = i.part->seat;
	out.propeller = i.part->propeller;
	out.jet = i.part->jet;
	const auto &all = serverMatter(server).table.substances();
	for (const std::string &id : i.part->matter) {
		const auto s = std::find_if(all.begin(), all.end(), [&](const matter::Substance &s) { return s.id == id; });
		if (s == all.end())
			throw BaseException("TypeScript mods: " + i.name + " is made of " + id + ", which isn't a substance");
		if (!(s->density_solid > 0))
			throw BaseException("TypeScript mods: " + i.name + " is made of " + id + ", which is never solid");
		out.stuffs.push_back({ (float)s->density_solid, s->friction ? (float)*s->friction : 0.6f });
	}
	return out;
}

} // namespace
