// Terraverse: the check's probe of digging, placing and what falls (sprint 119:
// apps/game/tests/checks/interact.sh), on a live server: what server/interact and server/kinds do
// in place of Lua's item.lua, item_entity.lua and falling.lua.
#include "tests/probe/probe.h"

#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/server/server.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/game/field/field.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/platform/base/serialization.h"
#include <sstream>
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/game/pointing/pointedthing.h"
#include "library/universe/form/shape/shape.h"
#include "library/universe/worlds/gen/flora/floragen/floragen.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <algorithm>
#include <memory>

namespace probe {

namespace {

// The dropped items lying round p: their items, as their entities hold them.
std::vector<std::string> itemsNear(Context &c, v3s16 p, float radius)
{
	std::vector<ServerActiveObject *> near;
	c.env().getObjectsInsideRadius(near, intToFloat(p, BS), radius * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY;
	});
	std::vector<std::string> out;
	for (ServerActiveObject *o : near) {
		auto *e = static_cast<EntitySAO *>(o);
		if (e->getName() == "__builtin:item")
			out.push_back(e->properties().wield_item);
	}
	return out;
}

// The dropped item nearest p, within a node: null if there's none.
EntitySAO *itemAt(Context &c, v3s16 p)
{
	std::vector<ServerActiveObject *> near;
	c.env().getObjectsInsideRadius(near, intToFloat(p, BS), 1.5f * BS, [](ServerActiveObject *o) {
		return !o->isGone() && o->getType() == ACTIVEOBJECT_TYPE_LUAENTITY &&
				static_cast<EntitySAO *>(o)->getName() == "__builtin:item";
	});
	return near.empty() ? nullptr : static_cast<EntitySAO *>(near.front());
}

// A torch (sprint 189, @terraverse/materials): it shines, stands on a floor, goes against each wall and under a
// ceiling, facing what it was put on, and comes off when that goes.
template <class Check>
void torches(Context &c, const Check &check, v3s16 O);

// How far something rises and falls while it lies still: the highest and lowest it's been seen.
struct Span { float low = 1e9f, high = -1e9f; float range() const { return high - low; } };

template <class Check>
void torches(Context &c, const Check &check, v3s16 O)
{
	const NodeDefManager *ndef = c.server()->ndef();
	const ContentFeatures &f = ndef->get("materials:torch");
	check(f.light_source == 13 && !f.walkable && f.drawtype == NDT_NODEBOX, "a torch shines, is walked through and has its own shape");
	// placed against `on` from `at`, it's there, facing it
	const auto put = [&](v3s16 on, v3s16 at, const std::string &what) {
		ItemStack stack("materials:torch", 4, 0, c.server()->idef());
		PointedThing pointed;
		pointed.type = POINTEDTHING_NODE;
		pointed.node_undersurface = on;
		pointed.node_abovesurface = at;
		const bool placed = interact::place(c.server()->world(), nullptr, stack, pointed);
		const MapNode n = c.env().getMap().getNode(at);
		const v3s16 facing = n.getWallMountedDir(ndef);
		check(placed && c.node(at) == "materials:torch" && at + facing == on,
				format("a torch goes %s, facing it (param2 %d)", what.c_str(), (int)n.param2));
	};
	const v3s16 base = O + v3s16(-4, 0, 3);
	put(base - v3s16(0, 1, 0), base, "on a floor");
	// it lights what's round it, by night: brightest beside it, less further off
	const auto night = [&](v3s16 p) { return (int)c.env().getMap().getNode(p).getLight(LIGHTBANK_NIGHT, ndef->getLightingFlags(c.env().getMap().getNode(p))); };
	const int beside = night(base + v3s16(1, 0, 0)), off = night(base + v3s16(4, 0, 0));
	check(beside >= 11 && off > 0 && off < beside, format("a torch lights what's round it: %d beside, %d four off", beside, off));
	for (const v3s16 side : { v3s16(1, 0, 0), v3s16(-1, 0, 0), v3s16(0, 0, 1), v3s16(0, 0, -1) }) {
		const v3s16 at = base + v3s16(0, 3, 0) + side * 2, wall = at + side;
		c.set(wall, "core:stone");
		put(wall, at, format("against a wall at (%d, %d)", side.X, side.Z));
	}
	const v3s16 roof = base + v3s16(0, 6, 0);
	c.set(roof, "core:stone");
	put(roof, roof - v3s16(0, 1, 0), "under a ceiling");
	// its wall dug, it comes off
	const v3s16 wall = base + v3s16(3, 3, 0);
	interact::dig(c.server()->world(), nullptr, wall);
	check(c.node(wall - v3s16(1, 0, 0)) == "air", "a torch comes off when its wall's dug");
}

} // namespace

void interactProbe(Context &c)
{
	struct Tally { int pass = 0, fail = 0; };
	auto t = std::make_shared<Tally>();
	const auto check = [&c, t](bool ok, const std::string &what) {
		(ok ? t->pass : t->fail)++;
		c.say(std::string("INTERACT ") + (ok ? "ok   " : "FAIL ") + what);
	};
	const v3s16 O(0, 10, 0);
	c.after(1, [&c, check, t, O] {
		c.emerge(O - v3s16(8, 4, 8), O + v3s16(8, 12, 8), [&c, check, t, O] {
			// a headless server has no players, so no active blocks: keep these, or what falls
			// and what's dropped is put away mid-air
			for (s16 x = -8; x <= 8; x += 8)
				for (s16 y = -4; y <= 12; y += 8)
					for (s16 z = -8; z <= 8; z += 8)
						c.keep(O + v3s16(x, y, z));
			for (s16 x = -6; x <= 6; x++)
				for (s16 z = -6; z <= 6; z++) {
					c.set(O + v3s16(x, -1, z), "core:stone");
					for (s16 y = 0; y <= 10; y++)
						c.set(O + v3s16(x, y, z), "air");
				}
			// a block dug falls where it was as itself
			const v3s16 dug = O + v3s16(-4, 0, 0);
			c.set(dug, "core:granite", 7);
			check(interact::dig(c.server()->world(), nullptr, dug), "granite can be dug");
			check(c.node(dug) == "air", "the dug block is gone");
			const auto lying = itemsNear(c, dug, 1.5f);
			check(lying.size() == 1 && lying[0].rfind("core:granite", 0) == 0,
					"it lies there as granite (found " + std::to_string(lying.size()) + ")");
			check(!lying.empty() && lying[0].find("palette_index") != std::string::npos,
					"and keeps its colour: " + (lying.empty() ? std::string("none") : lying[0]));
			// a block whose drop is another: grass gives dirt
			const v3s16 grass = O + v3s16(-4, 0, 3);
			c.set(grass, "core:grass");
			interact::dig(c.server()->world(), nullptr, grass);
			const auto dirt = itemsNear(c, grass, 1.5f);
			check(dirt.size() == 1 && dirt[0] == "core:dirt", "grass gives dirt");
			// a small plant broken gives what it's made of (sprint 171): a fruiting shrub, its sprig on a core:growth
			{
				const u32 seed = 12345;
				const flora::Forest &forest = c.server()->terra().forests->of(seed);
				int shrub = -1;
				for (size_t i = 0; i < forest.all().size() && shrub < 0; i++) {
					const flora::Lineage &l = forest.all()[i];
					if (std::string(flora::preset::rows()[l.preset].preset.id) == "shrub" && l.genes[(int)flora::Gene::Fruit] > 0)
						shrub = (int)i;
				}
				check(shrub >= 0, "a world has a fruiting shrub");
				flora::Site site;
				site.heat = terragen::ONE / 4;
				site.wet = terragen::ONE / 4;
				u32 id = 0;
				size_t fruits = 0;
				for (u32 roll = 0; roll < 64 && fruits == 0; roll++) {
					id = flora::Forest::idOf(shrub, site, roll);
					fruits = forest.graph(id)->fruits.size();
				}
				const v3s16 foot = O + v3s16(4, 0, -4);
				c.set(foot, "core:growth");
				MapBlock *block = c.env().getMap().getBlockNoCreateNoEx(getNodeBlockPos(foot));
				block->m_sprigs.set(foot - block->getPosRelative(), sprig::Sprig{ seed, id, sprig::Sprig::poseOf(0, false, false, 0) });
				check(interact::dig(c.server()->world(), nullptr, foot), "a small plant can be broken");
				check(c.node(foot) == "air", "and it's gone");
				check(block->m_sprigs.get(foot - block->getPosRelative()) == nullptr, "and its sprig with it");
				const auto parts = itemsNear(c, foot, 1.5f);
				std::string seen;
				bool stems = false, fruit = false;
				for (const std::string &i : parts) {
					seen += " [" + i + "]";
					stems = stems || i.rfind("core:stick", 0) == 0 || i.rfind("core:fibre", 0) == 0;
					fruit = fruit || (i.rfind("core:fruit", 0) == 0 && i.find("berry") != std::string::npos);
				}
				check(stems, "it gives its stems and leaves:" + seen);
				check(fruits == 0 || fruit, format("and its %d berries, by the handful, as its lineage's", (int)fruits));
			}
			// the quarter grid (sprint 171): a seed sown in a spot of earth, broken green gives the seed back; a ripe
			// one its crop; stone takes no seed; and the plot's kept by its block, saved and loaded
			{
				field::Field &field = *c.server()->terra().field;
				const v3s16 earth = O + v3s16(-2, -1, 4), rock = O + v3s16(-3, -1, 4);
				c.set(earth, "core:dirt");
				const auto plotAt = [&c](v3s16 p) {
					const MapBlock *b = c.env().getMap().getBlockNoCreateNoEx(getNodeBlockPos(p));
					return b ? b->m_plots.get(p - getNodeBlockPos(p) * MAP_BLOCKSIZE) : nullptr;
				};
				const auto refusal = [&](v3s16 p, int spot, const std::string &seed) {
					try {
						field.sow(c.server()->world(), p, spot, seed);
					} catch (const field::Field::Refused &e) {
						return std::string(e.what());
					}
					return std::string();
				};
				check(refusal(earth, 5, "core:wheat_seeds").empty(), "wheat seeds sow in earth");
				const plot::Plot *sown = plotAt(earth);
				const std::optional<u8> wheat = field.crops().sownBy("core:wheat_seeds");
				check(sown && wheat && sown->spots[5].plant == *wheat && !field.crops().ripe(sown->spots[5], crops::Crops::now(c.env())),
						"its spot holds wheat, green");
				check(!refusal(earth, 5, "core:wheat_seeds").empty(), "a spot holds one plant");
				check(!refusal(rock, 0, "core:wheat_seeds").empty(), "stone takes no seed: " + refusal(rock, 0, "core:wheat_seeds"));
				check(!refusal(earth, 6, "core:stick").empty(), "a stick isn't a seed");
				const std::optional<std::vector<ItemStack>> green = field.broken(c.server()->world(), earth, 5);
				bool seed_back = false, crop = false;
				for (const ItemStack &i : green ? *green : std::vector<ItemStack>())
					seed_back = seed_back || i.name == "core:wheat_seeds", crop = crop || i.name == "core:wheat";
				check(green && seed_back && !crop, "broken green, it gives its seed back, no wheat");
				check(!plotAt(earth), "and the spot's empty (the plot with it)");
				check(!field.broken(c.server()->world(), earth, 5), "an empty spot breaks to nothing");
				plot::Plot ripe;
				ripe.spots[9] = { *wheat, plot::WILD };
				c.env().getMap().setPlot(earth, ripe);
				const std::optional<std::vector<ItemStack>> grown = field.broken(c.server()->world(), earth, 9);
				crop = false;
				for (const ItemStack &i : grown ? *grown : std::vector<ItemStack>())
					crop = crop || i.name == "core:wheat";
				check(crop, "broken ripe, it gives wheat");
				ripe.spots[3] = { *wheat, 1234 };
				c.env().getMap().setPlot(earth, ripe);
				MapBlock *block = c.env().getMap().getBlockNoCreateNoEx(getNodeBlockPos(earth));
				std::ostringstream os(std::ios::binary);
				block->serialize(os, SER_FMT_VER_HIGHEST_WRITE, true, -1);
				MapBlock loaded(block->getPos(), c.server());
				std::istringstream is(os.str(), std::ios::binary);
				loaded.deSerialize(is, SER_FMT_VER_HIGHEST_READ, true);
				const plot::Plot *back = loaded.m_plots.get(earth - getNodeBlockPos(earth) * MAP_BLOCKSIZE);
				check(back && *back == ripe, "a block keeps its plots, saved and loaded");
				c.env().getMap().setPlot(earth, {});
			}
			// the seam can't be dug
			const v3s16 seam = O + v3s16(4, 0, 4);
			c.set(seam, "core:seam");
			check(!interact::dig(c.server()->world(), nullptr, seam) && c.node(seam) == "core:seam", "the seam can't be dug");
			// placed against the floor, it goes above what's pointed at; the stack's used
			ItemStack stack("core:log", 5, 0, c.server()->idef());
			PointedThing at;
			at.type = POINTEDTHING_NODE;
			at.node_undersurface = O + v3s16(2, -1, 0);
			at.node_abovesurface = O + v3s16(2, 0, 0);
			check(interact::place(c.server()->world(), nullptr, stack, at), "a log can be placed");
			check(c.node(O + v3s16(2, 0, 0)) == "core:log", "it's where it was put");
			check(stack.count == 4, "and one's gone from the stack");
			// a flower on its ground comes off when the ground goes
			const v3s16 ground = O + v3s16(0, 0, -3), flower = ground + v3s16(0, 1, 0);
			c.set(ground, "core:dirt");
			c.set(flower, "core:poppy");
			interact::dig(c.server()->world(), nullptr, ground);
			check(c.node(flower) == "air", "a poppy comes off when its ground's dug");
			const auto poppy = itemsNear(c, flower, 2);
			bool found = false;
			for (const std::string &i : poppy)
				found = found || i == "core:poppy";
			check(found, "and lies there as a poppy");
			torches(c, check, O);
			// sand over a hole falls, and lands as sand on the floor
			const v3s16 sand = O + v3s16(4, 4, -2);
			c.set(sand, "core:sand");
			interact::settle(c.env(), sand);
			check(c.node(sand) == "air", "sand over a hole falls");
			c.after(3, [&c, check, t, O, sand] {
				const v3s16 floor = O + v3s16(4, 0, -2);
				check(c.node(floor) == "core:sand", "and lands on the floor as sand (found " + c.node(floor) + ")");
				// items lying together become one stack
				const v3s16 heap = O + v3s16(-2, 0, -4);
				for (int i = 0; i < 3; i++)
					spawnItem(c.env(), intToFloat(heap, 1), ItemStack("core:dirt", 2, 0, c.server()->idef()));
				c.after(3, [&c, check, t, heap, O] {
					// (within a node, as far as a merge reaches: the dirt dug under the poppy above can
					// come to rest under 2 nodes off, and was counted)
					const auto merged = itemsNear(c, heap, 1);
					check(merged.size() == 1 && merged[0] == "core:dirt 6",
							"three drops of dirt lying together become one of 6 (found " + std::to_string(merged.size()) + ")");
					// a drop lies still where it lands: on whole stone, and on sand cut to half a
					// node, as smoothed and dug ground is (it once rose out of the cell it lay in,
					// "stuck", fell back, and rose again: a bob)
					const v3s16 cut = O + v3s16(2, 0, 4), whole = O + v3s16(-2, 0, 4);
					// (a patch, so there's no free side beside it: pushed out, it went up)
					shape::Shape half;
					for (int i = 0; i < 16; i++)
						for (int k = 0; k < 16; k++)
							for (int j = 0; j < 8; j++)
								half.set(v3s16(i, j, k), true);
					for (s16 x = -1; x <= 1; x++)
						for (s16 z = -1; z <= 1; z++) {
							c.set(cut + v3s16(x, 0, z), "core:sand");
							c.env().getMap().setShape(cut + v3s16(x, 0, z), half);
						}
					spawnItem(c.env(), intToFloat(cut, 1) + v3f(0, 0.5f, 0), ItemStack("core:dirt", 1, 0, c.server()->idef()));
					spawnItem(c.env(), intToFloat(whole, 1) + v3f(0, 0.5f, 0), ItemStack("core:dirt", 1, 0, c.server()->idef()));
					auto spans = std::make_shared<std::pair<Span, Span>>();
					// watched once it's landed, a second on, for 3 s
					for (int i = 0; i < 30; i++)
						c.after(2 + i * 0.1f, [&c, spans, cut, whole] {
							for (auto [p, span] : { std::pair{ cut, &spans->first }, std::pair{ whole, &spans->second } })
								if (EntitySAO *e = itemAt(c, p)) {
									span->low = std::min(span->low, e->getBasePosition().Y / BS);
									span->high = std::max(span->high, e->getBasePosition().Y / BS);
								}
						});
					c.after(5.2f, [&c, check, t, spans, cut] {
						check(spans->second.range() < 0.02f, format("a drop on stone lies still (rose and fell %.2f nodes)", spans->second.range()));
						check(spans->first.range() < 0.02f, format("and on sand cut to half a node (rose and fell %.2f nodes)", spans->first.range()));
						check(itemAt(c, cut) != nullptr, "the drop on the sand is still there");
						c.say(format("INTERACT pass %d fail %d", t->pass, t->fail));
						c.finish();
					});
				});
			});
		});
	});
}

} // namespace probe
