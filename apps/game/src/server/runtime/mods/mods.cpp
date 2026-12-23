// Terraverse: what TypeScript mods declare, registered beside the engine's own (sprint 119).
// See registry.h.
#include "src/server/runtime/mods/mods.h"

#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/server/runtime/mods/modapi/modapi.h"
#include "src/engine/build/define/registry.h"

#include "src/engine/platform/base/config.h"
#if CHECK_CLIENT_BUILD()
#endif

#include "src/engine/build/define/defs.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "library/universe/matter/matter/matter.h"
#include "src/server/server.h"
#include "src/engine/engine.h"
#include "src/server/runtime/mods/sidecar/sidecar.h"
#include "src/engine/runtime/game/arms/arms.h"
#include "src/engine/build/define/forms/forms.h"
#include "src/engine/runtime/state/terra.h"
#include <algorithm>
#include <stdexcept>

namespace {

void block(Server *server, const sidecar::Content::Block &b);
// A block's own shape (sprint 189): its boxes as a node box, standing or mounted.
void shaped(Json::Value &def, const sidecar::Content::Block &b);
Json::Value nodeBox(const sidecar::Content::Block::Box &b);
void item(Server *server, const sidecar::Content::Item &i);
parts::Part part(Server *server, const sidecar::Content::Item &i);
// What the mods declared as arms (sprint 154): their guns, grenades and detonators by name, their charges by content.
arms::Table armsOf(Server *server, const sidecar::Content &content);
// What the mods declared as spells (sprint 184), by item.
std::map<std::string, magic::Spell> spellsOf(const sidecar::Content &content);
// Their items' auras, by item.
std::map<std::string, std::string> aurasOf(const sidecar::Content &content);

} // namespace

void registerModContent(Server *server, const sidecar::Content &content)
{
	for (const sidecar::Content::Block &b : content.blocks)
		block(server, b);
	for (const sidecar::Content::Item &i : content.items)
		item(server, i);
	// what mods hear of their creatures (server/game/modapi): nothing, where no mods run
	server->terra().creatures = creatures::Creatures::boot(server->world(), content.creatures,
			server->modapi() ? server->modapi()->bodies.heard() : creatures::Heard{});
	engine::World &world = server->world();
	std::vector<effects_played::Played::Def> effects;
	for (const sidecar::Content::Effect &e : content.effects)
		effects.push_back({ .name = e.name, .json = e.json });
	server->terra().effects = effects_played::Played::boot({ .world = world, .defs = std::move(effects) });
	server->terra().auras = effects_played::Auras::boot({ .world = world, .played = *server->terra().effects, .auras = aurasOf(content) });
	server->terra().magic = magic::Magic::boot({ .world = world, .played = *server->terra().effects, .spells = spellsOf(content),
			.heard = server->modapi() ? server->modapi()->spells.heard() : magic::Heard{} });
	server->terra().arms = arms::Arms::boot({ .world = world, .table = armsOf(server, content), .played = server->terra().effects.get() });
}

namespace {

void block(Server *server, const sidecar::Content::Block &b)
{
	const matter::Matter &table = serverMatter(server->world()).table;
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
	if (b.light > 0) {
		def["light_source"] = b.light;
		def["paramtype"] = "light";
	}
	shaped(def, b);
	if (!b.solid)
		def["walkable"] = false;
	if (b.icon) {
		def["inventory_image"] = *b.icon;
		def["wield_image"] = *b.icon;
	}
	// TEMP(2026-11-18): every block digs like stone until its matter decides how
	def["groups"]["cracky"] = 3;
	def["_matter"]["matter"] = b.matter;
	def["_matter"]["share"] = b.share;
	if (server->getItemDefManager()->isKnown(b.name))
		throw BaseException("TypeScript mods: " + b.name + " is already a block or item");
	addBlock(server->world(), b.name, def);
}

void shaped(Json::Value &def, const sidecar::Content::Block &b)
{
	if (b.fixed.empty() && !b.mounted)
		return;
	def["drawtype"] = "nodebox";
	def["paramtype"] = "light"; // light passes what it doesn't fill
	def["sunlight_propagates"] = true;
	if (b.mounted) {
		// put on a floor, against a wall or under a ceiling, as it was placed, and falls when that goes
		def["paramtype2"] = "wallmounted";
		def["node_box"]["type"] = "wallmounted";
		def["node_box"]["wall_bottom"] = nodeBox((*b.mounted)[0]);
		def["node_box"]["wall_side"] = nodeBox((*b.mounted)[1]);
		def["node_box"]["wall_top"] = nodeBox((*b.mounted)[2]);
		def["groups"]["attached_node"] = 1;
		return;
	}
	def["node_box"]["type"] = "fixed";
	for (const auto &box : b.fixed)
		def["node_box"]["fixed"].append(nodeBox(box));
}

// Sixteenths from the block's corner → nodes from its centre, as defs reads a box.
Json::Value nodeBox(const sidecar::Content::Block::Box &b)
{
	Json::Value out(Json::arrayValue);
	for (const double n : b)
		out.append(n / 16 - 0.5);
	return out;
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
	// a hand tool of a form (an axe, a saw): a tool of that group, swinging as its form does (sprint 152)
	if (i.form) {
		if (!server->terra().forms->has(*i.form))
			throw BaseException("TypeScript mods: " + i.name + ": there's no form \"" + *i.form + "\" of tool (forms.json)");
		def = server->terra().forms->made(*i.form, def);
	}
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

arms::Table armsOf(Server *server, const sidecar::Content &content)
{
	arms::Table out;
	for (const sidecar::Content::Item &i : content.items) {
		if (i.gun)
			out.guns[i.name] = *i.gun;
		if (i.grenade)
			out.grenades[i.name] = *i.grenade;
		if (i.detonator)
			out.detonators[i.name] = *i.detonator;
		if (i.spout)
			out.spouts[i.name] = *i.spout;
	}
	for (const sidecar::Content::Block &b : content.blocks)
		if (b.charge)
			out.charges[server->ndef()->getId(b.name)] = *b.charge;
	return out;
}

std::map<std::string, magic::Spell> spellsOf(const sidecar::Content &content)
{
	std::map<std::string, magic::Spell> out;
	for (const sidecar::Content::Item &i : content.items)
		if (i.spell)
			out[i.name] = *i.spell;
	return out;
}

std::map<std::string, std::string> aurasOf(const sidecar::Content &content)
{
	std::map<std::string, std::string> out;
	for (const sidecar::Content::Item &i : content.items)
		if (i.aura)
			out[i.name] = *i.aura;
	for (const sidecar::Content::Block &b : content.blocks)
		if (b.aura)
			out[b.name] = *b.aura; // a torch held
	return out;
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
	const auto &all = serverMatter(server->world()).table.substances();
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
