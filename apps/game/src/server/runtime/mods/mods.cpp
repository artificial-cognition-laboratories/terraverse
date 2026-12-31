// Terraverse: what TypeScript mods declare, registered beside the engine's own (sprint 119).
// See registry.h.
#include "src/server/runtime/mods/mods.h"

#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/server/runtime/mods/modapi/modapi.h"
#include "src/server/runtime/mods/recipes.h"
#include "src/engine/build/define/registry.h"

#include "src/engine/platform/base/config.h"
#if CHECK_CLIENT_BUILD()
#endif

#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/items/craftdef.h"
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
void meshed(Json::Value &def, const sidecar::Content::Block &b);
Json::Value nodeBox(const sidecar::Content::Block::Box &b);
// A door's parts (sprint 199): beside the block (its lower half, the item), its twin hinged at the right, and the
// upper half of each when it's two tall; each part but the block hidden, and giving the block when it's dug.
void doorParts(Server *server, const sidecar::Content::Block &b, Json::Value def);
Json::Value tilesOf(const std::array<std::string, 6> &tiles, const char *modifier);
void item(Server *server, const sidecar::Content::Item &i);
parts::Part part(Server *server, const sidecar::Content::Item &i);
// What the mods declared as arms (sprint 154): their guns, grenades and detonators by name, their charges by content.
arms::Table armsOf(Server *server, const sidecar::Content &content);
// What the mods declared as spells (sprint 184), by item.
std::map<std::string, magic::Spell> spellsOf(const sidecar::Content &content);
// Their items' auras, by item.
std::map<std::string, std::string> aurasOf(const sidecar::Content &content);
std::map<std::string, stats::Imbue> imbuesOf(const sidecar::Content &content);

} // namespace

void registerModContent(Server *server, const sidecar::Content &content)
{
	for (const sidecar::Content::Block &b : content.blocks)
		block(server, b);
	for (const sidecar::Content::Item &i : content.items)
		item(server, i);
	server->terra().firing = mods::recipes::registered(server, content);
	server->terra().cookbook = mods::recipes::cookbook(content);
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
	world.stats.imbued(imbuesOf(content));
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
	def["tiles"] = tilesOf(b.tiles, "");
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
	if (b.station)
		def["_station"] = *b.station;
	if (b.toggles)
		def["_toggles"] = *b.toggles;
	if (b.high)
		def["_high"] = *b.high;
	if (b.away)
		def["_away"] = true;
	if (b.storage)
		def["_storage"] = b.storage;
	const auto pieceJson = [](const sidecar::Content::Block::Piece &p) {
		Json::Value v;
		v["name"] = p.name;
		for (const s16 o : p.offset)
			v["offset"].append(o);
		return v;
	};
	for (const sidecar::Content::Block::Piece &p : b.pieces)
		def["_pieces"].append(pieceJson(p));
	if (b.piece)
		def["_piece"] = pieceJson(*b.piece);
	if (b.mount)
		def["_mount"] = *b.mount;
	if (b.climbable)
		def["climbable"] = true;
	if (b.mesh)
		def["groups"]["creative_furniture"] = 1; // drawn from a shape: the catalogue's Furniture tab
	// (groups, so the client knows them: it sits the body down itself, client/world/player/perch.h)
	if (b.seat)
		def["groups"]["seat"] = b.seat;
	if (b.bed)
		def["groups"]["bed"] = 1;
	for (const std::string &t : b.tags)
		def["groups"][t] = 1;
	if (b.connects) {
		def["_connects"]["to"] = b.connects->to;
		def["_connects"]["ways"] = Json::arrayValue;
		for (const std::string &w : b.connects->ways)
			def["_connects"]["ways"].append(w);
	}
	if (b.twin_of) {
		def["drop"] = *b.twin_of;
		def["groups"]["not_in_creative_inventory"] = 1;
	}
	if (b.mesh)
		meshed(def, b);
	else
		shaped(def, b);
	if (!b.solid)
		def["walkable"] = false;
	// a grain: it turns to lie the way it's put down (against a wall, on its side), and a scene says its axis
	if (b.grain) {
		def["paramtype2"] = "facedir";
		def["_rotates"] = true;
	}
	if (b.icon) {
		def["inventory_image"] = *b.icon;
		if (!b.mesh) // (a mesh is held as itself)
			def["wield_image"] = *b.icon;
	}
	// TEMP(2026-11-18): every block digs like stone until its matter decides how
	def["groups"]["cracky"] = 3;
	def["_matter"]["matter"] = b.matter;
	def["_matter"]["share"] = b.share;
	if (b.swings || b.upper) {
		doorParts(server, b, def);
		return;
	}
	if (server->getItemDefManager()->isKnown(b.name))
		throw BaseException("TypeScript mods: " + b.name + " is already a block or item");
	addBlock(server->world(), b.name, def);
}

void doorParts(Server *server, const sidecar::Content::Block &b, Json::Value def)
{
	if (b.swings)
		def["paramtype2"] = "4dir"; // facing the one who placed it, and turned when it swings
	struct Part { std::string name; bool right, upper; };
	std::vector<Part> parts{ { b.name, false, false } };
	if (b.swings)
		parts.push_back({ b.name + "__right", true, false });
	if (b.upper) {
		parts.push_back({ b.name + "__upper", false, true });
		if (b.swings)
			parts.push_back({ b.name + "__right_upper", true, true });
	}
	for (const Part &part : parts) {
		Json::Value d = def;
		// the twin's its mirror image: its handle on the other side
		d["tiles"] = tilesOf(part.upper ? *b.upper : b.tiles, part.right ? "^[transformFX" : "");
		if (b.swings) {
			d["_swings"] = part.right ? "right" : "left";
			if (!part.right && !part.upper)
				d["_mirror"] = b.name + "__right";
		}
		const std::string lower = part.right ? b.name + "__right" : b.name;
		if (b.upper && !part.upper)
			d["_upper"] = lower + (part.right ? "_upper" : "__upper");
		if (part.upper)
			d["_lower"] = lower;
		if (part.name != b.name) {
			d["drop"] = b.name;
			d["groups"]["not_in_creative_inventory"] = 1;
		}
		if (server->getItemDefManager()->isKnown(part.name))
			throw BaseException("TypeScript mods: " + part.name + " is already a block or item");
		addBlock(server->world(), part.name, d);
	}
}

Json::Value tilesOf(const std::array<std::string, 6> &tiles, const char *modifier)
{
	Json::Value out(Json::arrayValue);
	for (const std::string &t : tiles)
		out.append(t + modifier);
	return out;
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

// A block made from a shape: its mesh, facing whoever placed it (4dir turns it, and its box), light through
// what it doesn't fill, selected and bumped into by the box round what's filled.
void meshed(Json::Value &def, const sidecar::Content::Block &b)
{
	def["drawtype"] = "mesh";
	def["mesh"] = *b.mesh;
	def["paramtype"] = "light";
	def["paramtype2"] = "4dir";
	def["sunlight_propagates"] = true;
	// selected by the box round it all; bumped into by the boxes after it, round its parts (sprint 201), or that one
	def["selection_box"]["type"] = "fixed";
	def["selection_box"]["fixed"].append(nodeBox(b.fixed.front()));
	def["collision_box"]["type"] = "fixed";
	for (size_t i = b.fixed.size() > 1 ? 1 : 0; i < b.fixed.size(); i++)
		def["collision_box"]["fixed"].append(nodeBox(b.fixed[i]));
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
	if (i.drink)
		def["groups"]["drink"] = 1; // (modapi/drinks)
	if (i.wear) {
		def["groups"]["wear"] = i.wear; // its slot (modapi/worn)
		def["type"] = "tool";           // one to a slot
	}
	for (const std::string &t : i.tags)
		def["groups"][t] = 1;
	if (!i.voxels || big)
		def["wield_image"] = i.icon;   // a wield image is drawn before anything else: none when there are voxels
	// a hand tool of a form (an axe, a saw): a tool of that group, swinging as its form does (sprint 152)
	try {
		if (i.form)
			def = server->terra().forms->made(*i.form, i.of.value_or(forms::STEEL), def);
		ItemDefinition d = defs::item(i.name, def);
		// (a machine's voxels are only how terra draws it: what's placed is its parts')
		if (i.part || !i.design)
			d.voxels = i.voxels;
		d.fitted = i.fitted;
		if (i.gun)
			d.works = moving::Works{ .action = i.gun->action, .loads = i.gun->loads, .interval = 1 / i.gun->rate, .recoil = arms::recoil(*i.gun),
				.draw = i.gun->draw, .zoom = i.gun->zoom, .pieces = i.moving };
		if (i.armour)
			d.armour = server->terra().armoury->made(*i.armour, i.of.value_or(forms::STEEL), i.wear);
		if (i.part)
			d.part = part(server, i);
		else if (i.design)
			d.stack_max = 1; // a machine: one to a slot
		server->getWritableItemDefManager()->registerItem(d);
	} catch (const std::invalid_argument &e) {
		throw BaseException("TypeScript mods: " + i.name + ": " + e.what());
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

std::map<std::string, stats::Imbue> imbuesOf(const sidecar::Content &content)
{
	std::map<std::string, stats::Imbue> out;
	for (const sidecar::Content::Item &i : content.items)
		if (!i.imbue_element.empty())
			out[i.name] = { .element = stats::element(i.imbue_element).value_or(stats::Element::Physical), .harm = i.imbue_harm };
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
