// Terraverse: what the world's made of, registered natively (sprint 119). See registry.h.
// Was builtin/game/world.lua, matter.lua, planet.lua and sidecar.lua.
#include "src/engine/build/define/registry.h"

#include "src/engine/platform/base/config.h"
#if CHECK_CLIENT_BUILD()
#endif

#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/materials/materials.h"
#include "src/engine/build/define/materials/soils.h"
#include "library/universe/matter/look/look.h"
#include "library/platform/error/error.h"
#include "src/engine/build/keep/emerge.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/build/make/biomes.h"
#include "src/engine/runtime/sim/rules/matter.h"
#include "library/universe/matter/matter/matter.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/terra.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <stdexcept>

namespace {

Json::Value read(const std::string &share, const std::string &file)
{
	Json::Value root;
	Json::CharReaderBuilder reader;
	std::string errors;
	std::istringstream in(worldData(share, file));
	if (!Json::parseFromStream(reader, in, &root, &errors))
		throw BaseException("world: " + file + " isn't JSON: " + errors);
	return root;
}

void alias(engine::World &world, const std::string &from, const std::string &to)
{
	world.items.get()->registerAlias(from, to);
}

Json::Value list(std::initializer_list<Json::Value> items)
{
	Json::Value out(Json::arrayValue);
	for (const Json::Value &v : items)
		out.append(v);
	return out;
}

// The world's own blocks, each as its definition (blocks.json). In order by name: the
// order doesn't matter, and a fixed one keeps content ids stable.
void worldBlocks(engine::World &world)
{
	const Json::Value blocks = read(world.share, "blocks.json")["blocks"];
	if (!blocks.isObject())
		throw BaseException("world: blocks.json is { \"blocks\": { name: definition } }");
	for (const std::string &name : blocks.getMemberNames()) // (sorted)
		addBlock(world, name, blocks[name]);
}

std::string weight(double kg)
{
	char s[32];
	if (kg >= 1000)
		std::snprintf(s, sizeof s, "%.2f t", kg / 1000);
	else
		std::snprintf(s, sizeof s, "%d kg", (int)std::floor(kg + 0.5));
	return s;
}

std::string lower(std::string s)
{
	std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
	return s;
}

// The matter's own blocks (sprint 119: were tf_matter's). The world's matter itself is
// native (server/matter.cpp): it registers every block that says what it's made of.
void matterBlocks(engine::World &world)
{
	// what each substance looks like alone, where looks.json says (painted at staging), else its colour
	const look::Catalogue looks = look::Catalogue::load(world.share + DIR_DELIM "matter");
	// The flame: the light of air that's burning. Never placed: the engine sets and clears
	// it where the world's matter burns (never the form air takes).
	{
		Json::Value def;
		def["description"] = "Flame";
		def["drawtype"] = "airlike";
		def["paramtype"] = "light";
		def["light_source"] = 12;
		def["sunlight_propagates"] = true;
		def["walkable"] = false;
		def["pointable"] = false;
		def["diggable"] = false;
		def["buildable_to"] = true;
		def["floodable"] = true;
		def["drop"] = "";
		def["groups"]["not_in_creative_inventory"] = 1;
		def["_matter"]["matter"] = "air";
		addBlock(world, "core:flame", def);
		alias(world, "tf_matter:flame", "core:flame");
	}
	// A vessel (sprint 79): a crucible holds what's put in it, and its matter does what it
	// would. The block is air that keeps what's put into it, so the world's physics runs it
	// like any other. The wiki's chemistry scenes are crucibles; in the world, nothing
	// fills one yet.
	{
		Json::Value def;
		def["description"] = "Crucible";
		def["drawtype"] = "nodebox";
		def["paramtype"] = "light";
		def["tiles"] = list({ "matter_substance.png^[multiply:#b0703c" });
		def["node_box"]["type"] = "fixed";
		def["node_box"]["fixed"] = list({
			list({ -0.4, -0.5, -0.4, 0.4, -0.4, 0.4 }),  // floor
			list({ -0.4, -0.4, -0.4, 0.4, 0.3, -0.32 }), // walls
			list({ -0.4, -0.4, 0.32, 0.4, 0.3, 0.4 }),
			list({ -0.4, -0.4, -0.32, -0.32, 0.3, 0.32 }),
			list({ 0.32, -0.4, -0.32, 0.4, 0.3, 0.32 }),
		});
		def["groups"]["cracky"] = 3;
		def["_matter"]["matter"] = "air";
		def["_matter"]["vessel"] = true;
		addBlock(world, "core:crucible", def);
		alias(world, "tf_matter:crucible", "core:crucible");
	}

	// A block of every substance the engine knows, so anything can be held, placed, heated
	// and mixed: its solid, its powder, and its liquid where it has one at 1 atm. Each is
	// the form its matter takes in that state, after the world's own blocks (lava still
	// cools into basalt). The catalogue shows each as it is at room temperature; the rest
	// exist for the physics.
	const matter::Matter &table = serverMatter(world).table;
	const auto groups = [](bool shown) {
		Json::Value g;
		g["cracky"] = 3;
		g["creative_matter"] = 1;
		if (!shown)
			g["not_in_creative_inventory"] = 1;
		return g;
	};
	// a levelled block: param2 says how full it is, in sixty-fourths (sprint 80)
	Json::Value levelled;
	levelled["type"] = "leveled";
	levelled["fixed"] = list({ -0.5, -0.5, -0.5, 0.5, 0.5, 0.5 });
	for (const matter::Substance &s : table.substances()) {
		char tint[8];
		std::snprintf(tint, sizeof tint, "#%06x", s.colour);
		const matter::State room = s.state(293.15, matter::ATMOSPHERE);
		const double density = s.density(room, 293.15, matter::ATMOSPHERE);
		const double melts = s.meltingPoint(std::max(matter::ATMOSPHERE, s.triple.p));
		const std::optional<double> boils = s.boilingPoint(matter::ATMOSPHERE);
		const std::string base = "core:" + s.id;
		const bool painted = looks.mineral(s.id).has_value();
		const auto face = [&](look::Form form) -> Json::Value {
			if (!painted)
				return std::string("matter_substance.png^[multiply:") + tint;
			Json::Value tile;
			tile["name"] = look::substanceTexture(s.id, form);
			tile["align_style"] = "world";
			tile["scale"] = look::SPAN;
			return tile;
		};

		// the solid: every substance has one (frozen nitrogen included)
		Json::Value solid;
		solid["description"] = s.name + " (" + s.formula + ")\n1 m³ · " + weight(density);
		solid["tiles"] = list({ face(look::Form::Solid) });
		solid["groups"] = groups(room == matter::State::Solid);
		solid["_matter"]["matter"] = s.id;
		solid["_matter"]["form"] = true;
		solid["_matter_generated"] = true;
		addBlock(world, base, solid);

		// its powder: poured, it heaps and slides (sprint 80); levelled by how much is there
		Json::Value powder;
		powder["description"] = s.name + " powder";
		powder["drawtype"] = "nodebox";
		powder["node_box"] = levelled;
		powder["paramtype"] = "light";
		powder["paramtype2"] = "leveled";
		powder["leveled"] = 64;
		powder["tiles"] = list({ face(look::Form::Powder) });
		powder["groups"] = groups(false);
		powder["drop"] = "";
		powder["_matter"]["matter"] = s.id;
		powder["_matter"]["form"] = true;
		powder["_matter"]["loose"] = true;
		powder["_matter_generated"] = true;
		addBlock(world, base + "_powder", powder);

		// the liquid, where it has one at 1 atm: a full block, and a puddle levelled by how
		// much is there; the world's matter runs both (sprint 80)
		std::vector<std::string> forms = { "", "_powder" };
		if ((!boils || *boils > melts) && melts < 3500) {
			const bool hot = melts > 700;
			Json::Value liquid;
			liquid["description"] = "Liquid " + lower(s.name) + " (" + s.formula + ")\n1 m³ · " + weight(density);
			liquid["drawtype"] = "liquid";
			liquid["tiles"] = list({ std::string("matter_liquid.png^[multiply:") + tint });
			liquid["use_texture_alpha"] = "blend";
			liquid["paramtype"] = "light";
			liquid["light_source"] = hot ? 10 : 0;
			liquid["walkable"] = false;
			liquid["pointable"] = true;
			liquid["buildable_to"] = false;
			liquid["liquid_move_physics"] = true;
			liquid["drowning"] = 1;
			liquid["damage_per_second"] = hot ? 6 : 0;
			liquid["post_effect_color"]["a"] = 160;
			liquid["post_effect_color"]["r"] = 120;
			liquid["post_effect_color"]["g"] = 120;
			liquid["post_effect_color"]["b"] = 130;
			liquid["groups"] = groups(room == matter::State::Liquid);
			liquid["_matter"]["matter"] = s.id;
			liquid["_matter"]["state"] = "liquid";
			liquid["_matter"]["form"] = true;
			liquid["_matter_generated"] = true;
			Json::Value puddle = liquid;
			addBlock(world, base + "_liquid", liquid);
			forms.push_back("_liquid");

			puddle["description"] = "Liquid " + lower(s.name);
			puddle["drawtype"] = "nodebox";
			puddle["node_box"] = levelled;
			puddle["paramtype2"] = "leveled";
			puddle["leveled"] = 64;
			puddle["groups"] = groups(false);
			puddle["groups"]["matter_puddle"] = 1; // sprint 81: liquid is a fill now; these become one on load
			puddle["drop"] = "";
			puddle["liquid_move_physics"] = false; // waded through, not swum
			puddle["drowning"] = 0;
			puddle.removeMember("post_effect_color");
			// the world's own wins where it has one (its shallow water is drawn as water)
			if (!world.items.get()->isKnown(base + "_puddle"))
				addBlock(world, base + "_puddle", puddle);
			forms.push_back("_puddle");
		}
		// worlds saved while these were tf_matter's
		for (const std::string &form : forms)
			alias(world, "tf_matter:" + s.id + form, base + form);
	}
}

// The planet's own blocks (sprint 119: were tf_planet's).
void planetBlocks(engine::World &world)
{
	// The seam: every node that is no cell, between the planet's regions. A wall nothing
	// passes, never drawn; the generator places it (mapgen_seam), cell by cell.
	Json::Value seam;
	seam["description"] = "Seam (between the planet's regions)";
	seam["drawtype"] = "airlike";
	seam["paramtype"] = "light";
	seam["sunlight_propagates"] = true; // no shadow along the joins
	seam["walkable"] = true;
	seam["pointable"] = false;
	seam["diggable"] = false;
	seam["buildable_to"] = false;
	seam["is_ground_content"] = false;
	seam["drop"] = "";
	seam["groups"]["not_in_creative_inventory"] = 1;
	addBlock(world, "core:seam", seam);
	alias(world, "mapgen_seam", "core:seam");
	alias(world, "tf_planet:seam", "core:seam"); // worlds saved before it was the engine's

	// TEMP(2026-10-27): the debug sphere's paints (planet_atlas_debug, sprint 30): a cell
	// coloured by what it is, its edges lined so the grid shows.
	const std::pair<const char *, const char *> paints[] = {
		{ "segment_a", "#8a9a8f" }, { "segment_b", "#a7b5aa" }, { "cap", "#5f86c4" },
		{ "core", "#7a5aa6" }, { "segment_seam", "#e0b050" }, { "cap_edge", "#f08a3c" },
		{ "cut", "#e8463a" }, { "core_edge", "#d36ca0" }, { "line", "#3b4a45" },
	};
	for (const auto &[name, colour] : paints) {
		Json::Value def;
		def["description"] = std::string("Atlas debug: ") + name;
		def["tiles"] = list({ std::string("[fill:16x16:") + colour + "^[fill:16x1:0,0:#00000050^[fill:1x16:0,0:#00000050" });
		def["groups"]["cracky"] = 3;
		def["groups"]["not_in_creative_inventory"] = 1;
		def["is_ground_content"] = false;
		addBlock(world, std::string("core:atlas_debug_") + name, def);
		alias(world, std::string("tf_planet:debug_") + name, std::string("core:atlas_debug_") + name);
	}
}

// What the generator places: its biomes (generate/biomes.h, the client's land maker reads them too).
void generated(engine::World &world)
{
	EmergeManager *emerge = world.emerge.get();
	if (!emerge)
		return; // nothing's generated (the unit tests' mock server)
	readBiomes(*emerge->getWritableBiomeManager(), *world.nodes.get());
}

} // namespace

void addBlock(engine::World &world, const std::string &name, const Json::Value &def)
{
	defs::Block b;
	try {
		b = defs::block(name, def);
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("blocks: ") + e.what());
	}
	if (world.items->isKnown(name))
		throw BaseException("blocks: " + name + " is registered twice");
	world.items->registerItem(b.item);
	const content_t id = world.nodes->set(name, std::move(b.node));
	if (id == CONTENT_IGNORE)
		throw BaseException("blocks: there's no room for " + name + " (about 32 000 blocks at most)");
}

std::string worldData(const std::string &file)
{
	return worldData(porting::path_share, file);
}

std::string worldData(const std::string &share, const std::string &file)
{
	const std::string path = share + DIR_DELIM "world" DIR_DELIM + file;
	std::string text;
	if (!fs::ReadFile(path, text))
		throw BaseException("world: " + path + " is missing");
	return text;
}

void registerContent(engine::World &world)
{
	// the hand: what digs when nothing's held
	try {
		world.items.get()->registerItem(defs::item("", read(world.share, "hand.json")["hand"]));
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("world: hand.json: ") + e.what());
	}
	// what a hand tool is: an axe, a saw; a mod's items say theirs (sprint 152)
	try {
		const gear::Materials materials = gear::Materials::load(world.share + DIR_DELIM "matter");
		world.terra->forms = forms::Forms::boot(read(world.share, "forms.json"), materials);
		world.terra->armoury = forms::Armoury::boot(read(world.share, "armour.json"), materials);
		world.terra->melee = std::make_unique<melee::Melee>(melee::Melee::Opts{ .world = world });
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("world: what gear's made as: ") + e.what());
	} catch (const err::Error &e) {
		throw BaseException(std::string("world: ") + e.what());
	}
	const forms::Forms &tool_forms = *world.terra->forms;
	// blocks placed and carved by parts (sprint 192)
	world.terra->cuts = std::make_unique<cut::Cuts>();
	// felling: what chops a standing tree (sprint 152)
	try {
		world.terra->hits = std::make_unique<breaking::Hits>(breaking::Hits::Opts{ .world = world });
		world.terra->fell = fell::Fell::boot(read(world.share, "fell.json"), tool_forms, *world.terra->hits);
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("world: fell.json: ") + e.what());
	}
	// digging by hand: the shovel, and the scoops it moves (sprint 124)
	try {
		world.terra->digs = dig::Digs::boot(world, read(world.share, "digs.json"), tool_forms);
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("world: digs.json: ") + e.what());
	}
	// what a small plant broken gives: its parts (sprint 171)
	try {
		world.terra->harvest = harvest::Harvest::boot(read(world.share, "plants.json"), world.items.get());
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("world: plants.json: ") + e.what());
	}
	worldBlocks(world);
	soils::registerBlocks(world);
	matterBlocks(world);
	materials::registerBlocks(world); // after the substances': a blend's block never takes a substance's name
	planetBlocks(world);
	// the quarter grid's plants: their sprites and what they give (sprint 171)
	try {
		world.terra->field = field::Field::boot(world, read(world.share, "crops.json"));
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("world: crops.json: ") + e.what());
	}
	const Json::Value aliases = read(world.share, "aliases.json")["aliases"];
	for (const std::string &from : aliases.getMemberNames())
		alias(world, from, aliases[from].asString());
	try {
		world.terra->field->resolve(world);
	} catch (const std::invalid_argument &e) {
		throw BaseException(std::string("world: crops.json: ") + e.what());
	}
	generated(world);
}
