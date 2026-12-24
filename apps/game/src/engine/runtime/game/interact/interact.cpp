// Terraverse: digging, placing and what falls (sprint 119). See interact.h.
#include "library/platform/error/error.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/interact/formed.h"
#include "src/engine/runtime/game/interact/doors.h"
#include "src/engine/runtime/game/interact/pieces.h"
#include "src/engine/runtime/game/interact/connects.h"
#include "src/engine/runtime/game/stations/stations.h"

#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/game/creatures/creatures.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/engine.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/platform/util/text/string.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/items/tool.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include <cmath>
#include <random>

namespace interact {

namespace {

float random(float lo, float hi)
{
	static std::mt19937 rng(std::random_device{}());
	return std::uniform_real_distribution<float>(lo, hi)(rng);
}

std::string where(v3s16 p)
{
	return "(" + std::to_string(p.X) + "," + std::to_string(p.Y) + "," + std::to_string(p.Z) + ")";
}

// The colour a block's param2 holds, for one that takes it from a palette: by how many
// of param2's values a colour spans (the rest say which way it faces).
std::optional<u32> colourSpan(ContentParamType2 type)
{
	switch (type) {
	case CPT2_COLOR: return 1;
	case CPT2_COLORED_WALLMOUNTED: return 8;
	case CPT2_COLORED_FACEDIR: return 32;
	case CPT2_COLORED_4DIR: return 4;
	case CPT2_COLORED_DEGROTATE: return 32;
	default: return std::nullopt;
	}
}


bool creative(engine::World &world, PlayerSAO *sao)
{
	return sao && world.people.creative(sao);
}

// A block that hangs from what's beside it (a flower on its ground): which way that is.
v3s16 attachedTo(const ContentFeatures &f, MapNode n, int rating)
{
	if (rating == 3)
		return v3s16(0, -1, 0); // always the floor
	if (rating == 4)
		return v3s16(0, 1, 0); // always the ceiling
	if (f.param_type_2 == CPT2_WALLMOUNTED || f.param_type_2 == CPT2_COLORED_WALLMOUNTED) {
		static const v3s16 WALL[6] = { { 0, 1, 0 }, { 0, -1, 0 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
		return WALL[std::min<u8>(n.param2 & 7, 5)];
	}
	return v3s16(0, -1, 0);
}

bool supported(ServerEnvironment &env, v3s16 p, MapNode n)
{
	const NodeDefManager *ndef = env.getGameDef()->ndef();
	const ContentFeatures &f = ndef->get(n);
	const int rating = itemgroup_get(f.groups, "attached_node");
	if (rating == 0)
		return true;
	const MapNode on = env.getMap().getNode(p + attachedTo(f, n, rating));
	return on.getContent() == CONTENT_IGNORE || ndef->get(on).walkable;
}

} // namespace

std::vector<ItemStack> drops(const NodeDefManager *ndef, IItemDefManager *idef, MapNode n)
{
	const ContentFeatures &f = ndef->get(n);
	const std::optional<u32> span = colourSpan(f.param_type_2);
	ItemStack s(f.name, 1, 0, idef);
	if (f.drop) {
		if (f.drop->empty())
			return {};
		s = ItemStack();
		s.deSerialize(*f.drop, idef);
	}
	// its colour, which for a soil is what it's made of: one that drops another (turf: the soil under its grass)
	// gives it the same
	if (span)
		s.metadata.setString("palette_index", std::to_string(n.param2 / *span * *span));
	return { s };
}

void scatter(ServerEnvironment &env, v3s16 p, const std::vector<ItemStack> &items)
{
	for (const ItemStack &item : items) {
		const v3f at = intToFloat(p, 1) + v3f(random(-0.2f, 0.2f), 0.1f, random(-0.2f, 0.2f));
		if (EntitySAO *obj = spawnItem(env, at, item))
			obj->setVelocity(v3f(random(-0.5f, 0.5f), 1.5f, random(-0.5f, 0.5f)) * BS);
	}
}

bool dig(engine::World &world, PlayerSAO *digger, v3s16 p)
{
	ServerEnvironment &env = *world.env;
	const MapNode n = env.getMap().getNode(p);
	const ContentFeatures &f = world.nodes->get(n);
	const std::string who = digger ? digger->getPlayer()->getName() : "";
	if (n.getContent() == CONTENT_IGNORE || !f.diggable) {
		if (digger)
			infostream << who << " tried to dig " << f.name << ", which can't be dug, at " << where(p) << std::endl;
		return false;
	}
	// a mod's guard on the area (server/game/modapi/blocks.h): the player's told why not
	if (const std::optional<std::string> why = world.people.refuses(engine::People::Act::Break, digger, p)) {
		world.people.notify(who, *why);
		return false;
	}
	if (digger)
		actionstream << who << " digs " << f.name << " at " << where(p) << std::endl;

	// (a small plant gives what it's made of, sprint 171)
	const std::optional<std::vector<ItemStack>> plant = world.terra->harvest->broken(env.getMap(), p, world.items.get(), *world.terra->forests);
	const std::vector<ItemStack> given = plant ? *plant : drops(world.nodes.get(), world.items.get(), n);
	if (digger && !creative(world, digger)) {
		// the tool wears with use
		ItemStack selected, hand;
		ItemStack tool = digger->getWieldedItem(&selected, &hand);
		const DigParams dp = getDigParams(f.groups, &tool.getToolCapabilities(world.items.get(), &hand), tool.wear);
		if (selected.addWear(dp.wear, world.items.get()))
			digger->setWieldedItem(selected);
	}
	// a door, a big piece goes whole, the rest giving nothing; a store's things fall out (sprints 199, 201)
	const pieces::Whole whole = pieces::whole(*world.nodes, env.getMap(), p);
	scatter(env, p, given);
	scatter(env, p, stations::Stations::emptied(env.getMap(), whole.first));
	env.removeNode(p);
	for (const v3s16 o : whole.others)
		env.removeNode(o);
	world.people.done(engine::People::Act::Break, p, f.name, who);
	settle(env, p);
	for (const v3s16 o : whole.others)
		settle(env, o);
	return true;
}

bool place(engine::World &world, PlayerSAO *placer, ItemStack &stack, const PointedThing &pointed)
{
	const IItemDefManager *idef = world.items.get();
	const ItemDefinition &def = stack.getDefinition(idef);
	// a mod's machine or part is stood there whole (sprint 142)
	if (workshop::Workshop *w = world.machines.get(); placer && w->designed(def.name) && pointed.type == POINTEDTHING_NODE) {
		try {
			w->stand(*placer, def.name, pointed.node_abovesurface);
		} catch (const err::Error &e) {
			world.people.notify(placer->getPlayer()->getName(), e.headline());
		}
		return false; // (creative: it's still in hand)
	}
	// an egg hatches where it's put, the creature facing away from who put it (sprint 177)
	const creatures::Creatures *eggs = world.terra->creatures.get();
	if (const std::optional<std::string> species = eggs ? eggs->hatches(def.name) : std::nullopt; species && pointed.type == POINTEDTHING_NODE) {
		const v3f look = placer ? lookDir(placer) : v3f(0, 0, 1);
		const v3f feet = intToFloat(pointed.node_abovesurface, BS) - v3f(0, 0.5f * BS, 0);
		if (!creatures::Creatures::hatch(*world.env, {.species = *species, .feet = feet, .heading = std::atan2(look.X, look.Z), .origin = creatures::Origin::Egg}))
			return false;
		actionstream << (placer ? placer->getPlayer()->getName() : "") << " hatches a " << *species << " at " << where(pointed.node_abovesurface) << std::endl;
		if (!creative(world, placer))
			stack.takeItem(1);
		return true;
	}
	if (def.type != ITEM_NODE || pointed.type != POINTEDTHING_NODE)
		return false;
	ServerEnvironment &env = *world.env;
	const NodeDefManager *ndef = world.nodes.get();
	const std::string who = placer ? placer->getPlayer()->getName() : "";
	const v3s16 under = pointed.node_undersurface, above = pointed.node_abovesurface;
	bool ok_under, ok_above;
	const MapNode n_under = env.getMap().getNode(under, &ok_under), n_above = env.getMap().getNode(above, &ok_above);
	if (!ok_under || !ok_above) {
		infostream << who << " tried to place " << def.name << " where the map isn't loaded, at " << where(above) << std::endl;
		return false;
	}
	const ContentFeatures &f_under = ndef->get(n_under), &f_above = ndef->get(n_above);
	if (!f_under.buildable_to && !f_above.buildable_to) {
		infostream << who << " tried to place " << def.name << " where something is, at " << where(above) << std::endl;
		return false;
	}
	// into what's pointed at, if it gives way (snow), else beside it
	const v3s16 at = f_under.buildable_to ? under : above;
	const ContentFeatures &f = ndef->get(def.name);
	MapNode n(ndef->getId(def.name));

	if (def.place_param2) {
		n.param2 = *def.place_param2;
	} else if (f.rotates && placer) {
		// facing the way it's put down: on its side against a wall (or, sneaking, the
		// other way round), upside down under a ceiling
		static const u8 WALL[4] = { 9, 18, 7, 12 }, CEILING[4] = { 20, 23, 22, 21 };
		const u8 facing = facedirOf(lookDir(placer));
		bool wall = above.Y == under.Y;
		const bool ceiling = !wall && above.Y < under.Y;
		if (f_under.buildable_to)
			wall = false;
		if (placer->getPlayer()->getPlayerControl().sneak)
			wall = !wall;
		n.param2 = wall ? WALL[facing] : ceiling ? CEILING[facing] : facing;
	} else if (f.param_type_2 == CPT2_FACEDIR || f.param_type_2 == CPT2_COLORED_FACEDIR ||
			f.param_type_2 == CPT2_4DIR || f.param_type_2 == CPT2_COLORED_4DIR) {
		if (placer)
			n.param2 = facedirOf(intToFloat(above, BS) - placer->getBasePosition());
	} else if (f.param_type_2 == CPT2_WALLMOUNTED || f.param_type_2 == CPT2_COLORED_WALLMOUNTED) {
		const v3s16 d = under - above;
		n.param2 = d.Y < 0 ? 1 : d.Y > 0 ? 0 : d.X > 0 ? 2 : d.X < 0 ? 3 : d.Z > 0 ? 4 : 5; // toward what it hangs on, as attachedTo reads it
	}
	// a coloured block keeps the colour it was dug with
	if (const std::string index = stack.metadata.getString("palette_index"); !index.empty() && !def.place_param2) {
		if (const std::optional<u32> span = colourSpan(f.param_type_2)) {
			const u32 colour = (u32)stoi(index) / *span;
			n.param2 = (u8)(colour * *span + n.param2 % *span);
		}
	}
	// a door's mirror where they aim right of its middle, its upper half above it (sprint 199); high: on a ceiling or a side's top
	const bool high = above.Y < under.Y || (above.Y == under.Y && pointed.intersection_point.Y / BS > above.Y);
	const doors::Placing door = placer ? doors::placing(*ndef, n, at, { .eye = placer->getEyePosition(), .look = lookDir(placer), .high = high })
			: doors::Placing{ .lower = n };
	n = door.lower;
	// mounted against a wall or under a ceiling, and a big piece's other blocks where there's room (sprint 201)
	const pieces::Put put = pieces::put(*ndef, env.getMap(), n, { .under = under, .above = above, .at = at });
	if (put.refused) {
		world.people.notify(who, *put.refused);
		return false;
	}
	n = put.n;
	for (const auto &[p, _] : put.rest)
		if (const std::optional<std::string> why = world.people.refuses(engine::People::Act::Place, placer, p)) {
			world.people.notify(who, *why);
			return false;
		}
	if (door.upper_at) {
		bool loaded;
		const MapNode over = env.getMap().getNode(*door.upper_at, &loaded);
		if (!loaded || !ndef->get(over).buildable_to) {
			infostream << who << " tried to place " << def.name << " where there's no room above, at " << where(at) << std::endl;
			return false;
		}
		if (const std::optional<std::string> why = world.people.refuses(engine::People::Act::Place, placer, *door.upper_at)) {
			world.people.notify(who, *why);
			return false;
		}
	}
	if (!supported(env, at, n)) {
		actionstream << def.name << " can't be placed at " << where(at) << ": nothing holds it there" << std::endl;
		return false;
	}

	if (const std::optional<std::string> why = world.people.refuses(engine::People::Act::Place, placer, at)) {
		world.people.notify(who, *why);
		return false;
	}
	// held in a form (a stair, a slab), it's laid as that shape
	const Formed form = formed(stack, f, placer, under, above);
	if (form.refused) {
		world.people.notify(who, *form.refused);
		return false;
	}
	actionstream << who << " places node " << def.name << (form.shape ? " (" + stack.metadata.getString("form") + ")" : "") << " at " << where(at) << std::endl;
	env.setNode(at, n);
	if (door.upper_at)
		env.setNode(*door.upper_at, door.upper);
	for (const auto &[p, piece] : put.rest)
		env.setNode(p, piece);
	if (form.shape) // (after: setting a node drops its shape)
		env.getMap().setShape(at, *form.shape);
	world.people.done(engine::People::Act::Place, at, def.name, who);
	// a charge is kept by whoever placed it, for their detonator (sprint 154)
	if (const arms::Arms *a = world.terra->arms.get(); a && a->table.charges.count(n.getContent()))
		world.terra->arms->charges.placed(at, who);
	// in creative, what's in hand never runs out
	if (!creative(world, placer))
		stack.takeItem(1);
	settle(env, at);
	return true;
}

void drop(engine::World &world, PlayerSAO *placer, ItemStack &stack)
{
	if (stack.empty())
		return;
	const v3f from = placer->getBasePosition() / BS + v3f(0, 1.2f, 0);
	EntitySAO *obj = spawnItem(*world.env, from, stack);
	if (!obj)
		return;
	const v3f dir = lookDir(placer);
	obj->setVelocity(v3f(dir.X * 2.9f, dir.Y * 2.9f + 2, dir.Z * 2.9f) * BS);
	actionstream << placer->getPlayer()->getName() << " drops " << stack.getItemString(false) << std::endl;
	stack.clear();
}

bool settleOne(ServerEnvironment &env, v3s16 p)
{
	Map &map = env.getMap();
	const NodeDefManager *ndef = env.getGameDef()->ndef();
	const MapNode n = map.getNode(p);
	if (n.getContent() == CONTENT_IGNORE || n.getContent() == CONTENT_AIR)
		return false;
	const ContentFeatures &f = ndef->get(n);
	if (itemgroup_get(f.groups, "falling_node") != 0) {
		bool loaded;
		const MapNode below = map.getNode(p + v3s16(0, -1, 0), &loaded);
		if (loaded && below.getContent() != CONTENT_IGNORE) {
			const ContentFeatures &fb = ndef->get(below);
			const bool same = below.getContent() == n.getContent();
			const bool floats = itemgroup_get(f.groups, "float") > 0;
			// a levelled block falls into one of its own that has room
			if (same && fb.param_type_2 == CPT2_LEVELED && below.getLevel(ndef) < below.getMaxLevel(ndef))
				return spawnFalling(env, p, n);
			// else only through what it would fall through: what's not solid, or gives way;
			// a block that floats doesn't sink in a liquid
			if (!same && (!fb.walkable || fb.buildable_to) &&
					(!floats || fb.liquid_type == LIQUID_NONE ||
						(f.liquid_type == LIQUID_SOURCE && fb.liquid_type != LIQUID_SOURCE)))
				return spawnFalling(env, p, n);
		}
	}
	if (!supported(env, p, n)) {
		// what hung from what's gone comes off, as items
		const std::vector<ItemStack> given = drops(env.getGameDef()->ndef(), env.getGameDef()->idef(), n);
		env.removeNode(p);
		for (const ItemStack &item : given)
			spawnItem(env, intToFloat(p, 1) + v3f(random(-0.25f, 0.25f), random(-0.25f, 0.25f), random(-0.25f, 0.25f)), item);
		return true;
	}
	return false;
}

void settle(ServerEnvironment &env, v3s16 p)
{
	connects::around(env, p); // a fence beside it joins it, or lets go (sprint 201)
	// Each neighbour that falls has its own neighbours looked at, as a walk: below first
	// (likely, and before what's above it), then the sides, the place itself, and above
	// last, so a column over it falls all at once.
	static const v3s16 ROUND[11] = {
		{ -1, -1, 0 }, { 1, -1, 0 }, { 0, -1, -1 }, { 0, -1, 1 }, { 0, -1, 0 },
		{ -1, 0, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, 0, 0 }, { 0, 1, 0 },
	};
	struct Visit { v3s16 p; int next; };
	std::vector<Visit> stack;
	int next = 0;
	while (true) {
		stack.push_back({ p, next });
		p += ROUND[next];
		if (settleOne(env, p)) {
			next = 0; // something fell: walk round where it was
			continue;
		}
		// back to where we were, to look at its next neighbour
		while (true) {
			const Visit v = stack.back();
			stack.pop_back();
			p = v.p;
			next = v.next;
			if (stack.empty() && next == 10)
				return;
			if (next < 10)
				break;
		}
		next++;
	}
}

u8 facedirOf(v3f dir)
{
	return std::fabs(dir.X) > std::fabs(dir.Z) ? (dir.X < 0 ? 3 : 1) : (dir.Z < 0 ? 2 : 0);
}

v3f lookDir(PlayerSAO *sao)
{
	const float pitch = sao->getRadLookPitchDep(), yaw = sao->getRadYawDep();
	return v3f(std::cos(pitch) * std::cos(yaw), std::sin(pitch), std::cos(pitch) * std::sin(yaw));
}

} // namespace interact
