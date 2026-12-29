// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/fell/chops.h"
#include "library/platform/error/error.h"
#include "src/engine/runtime/game/fell/errors.gen.h"
#include "src/engine/runtime/state/terra.h"

#include "src/engine/runtime/game/breaking/hits.h"

#include "src/engine/runtime/game/fell/judge.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/forms/forms.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/sim/machines/workshop/motion.h"
#include "src/engine/runtime/sim/machines/workshop/workshop.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/inventory.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/util/text/string.h"
#include <algorithm>
#include <cstdlib>
#include <stdexcept>

namespace fell {

namespace {
using defs::need;
constexpr s32 S = shape::STEPS;
constexpr float CHIPS_FLY = 5; // m/s a bite's chips leave the notch at, at most: an axe's, swung
std::optional<v3s16> vec(const Json::Value &v);
// floored, as the world's grid is
s32 down(s32 v) { return v >= 0 ? v / S : -((-v + S - 1) / S); }
v3s16 nodeOf(v3s32 c) { return v3s16((s16)down(c.X), (s16)down(c.Y), (s16)down(c.Z)); }
} // namespace

std::map<std::string, Chops::Tool> Chops::read(const Json::Value &table)
{
	std::map<std::string, Tool> out;
	const Json::Value &tools = need(table, "tools", "fell.json");
	for (const std::string &name : tools.getMemberNames()) {
		const Json::Value &t = tools[name];
		Tool tool;
		for (const Json::Value &g : need(t, "fells", name)) {
			if (!g.isString())
				throw std::invalid_argument(name + ": fells is a list of groups");
			tool.fells.push_back(g.asString());
		}
		const Json::Value &b = need(t, "bite", name);
		tool.bite = { need(b, "high", name).asInt(), need(b, "wide", name).asInt(), need(b, "deep", name).asInt() };
		if (tool.fells.empty() || tool.bite.high < 1 || tool.bite.high > S || S % tool.bite.high != 0 ||
				tool.bite.wide < 1 || tool.bite.wide > 2 * S || tool.bite.deep < 1 || tool.bite.deep > S)
			throw std::invalid_argument(name + ": fells at least one group; a bite's high divides a block, wide is at most two, deep one");
		for (const std::string &field : t.getMemberNames())
			if (field != "fells" && field != "bite")
				throw std::invalid_argument(name + ": no field called " + field);
		out[name] = tool;
	}
	return out;
}

void Chops::tell(engine::World &world, RemotePlayer *player) const
{
	Json::Value v;
	v["tools"] = Json::Value(Json::objectValue);
	// (by item, every tool of each form: what the client knows a held thing by)
	for (const auto &[form, tool] : o.tools)
		for (const std::string &item : o.forms.items(*world.items.get(), form))
			for (const std::string &g : tool.fells)
				v["tools"][item].append(g);
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	world.people.ui(player, "fell", Json::writeString(writer, v));
}

std::optional<Snap> Chops::take(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	const std::string name = who->getPlayer()->getName();
	const std::optional<v3s16> node = vec(payload["node"]), face = vec(payload["face"]), aim = vec(payload["aim"]);
	if (!node || !face || !aim || std::abs(face->X) + std::abs(face->Y) + std::abs(face->Z) != 1 || !shape::Shape::inside(*aim)) {
		warningstream << "fell: " << name << " chopped something that isn't { node, face, aim }" << std::endl;
		return std::nullopt;
	}
	if (who->getEyePosition().getDistanceFrom(intToFloat(*node, BS)) > REACH * BS) {
		warningstream << "fell: " << name << " chopped out of reach, at " << *node << std::endl;
		return std::nullopt;
	}
	ItemStack selected, hand;
	try {
		const std::optional<std::string> form = o.forms.of(world.items.get()->get(who->getWieldedItem(&selected, &hand).name));
		const std::optional<Snap> snap = chop(world, form.value_or(""), *node, *face, *aim);
		wear::use(world, *who);
		actionstream << "fell: " << name << " chopped the trunk at " << *node << (snap ? ", and it snapped" : "")
				<< std::endl;
		return snap;
	} catch (const err::Error &e) {
		world.people.notify(name, e.headline());
		return std::nullopt;
	}
}

std::optional<Snap> Chops::chop(engine::World &world, const std::string &held, v3s16 node, v3s16 face, v3s16 aim)
{
	Map &map = world.env->getMap();
	const MapNode n = map.getNode(node);
	const ContentFeatures &f = world.nodes.get()->get(n);
	auto tool = o.tools.find(held);
	if (tool == o.tools.end() || std::none_of(tool->second.fells.begin(), tool->second.fells.end(),
					[&](const std::string &g) { return f.groups.count(g) > 0; }))
		err::fail(fell::errors::NeedAxe);
	if (face.Y != 0)
		err::fail(fell::errors::ChopFromSide);
	const std::optional<Trees::Tree> tree = o.trees.at(map, node, *world.terra->forests);
	if (!tree)
		err::fail(fell::errors::NotStandingTree);
	const content_t wood = n.getContent();
	// each node's sixteenths read once: none where it isn't the tree's wood
	std::map<v3s16, std::optional<shape::Shape>> now;
	const auto read = [&](v3s16 at) -> const std::optional<shape::Shape> & {
		auto it = now.find(at);
		if (it == now.end()) {
			std::optional<shape::Shape> s;
			bool valid;
			const MapNode m = map.getNode(at, &valid);
			if (valid && m.getContent() == wood && tree->grew(at)) {
				const shape::Shape *cut = map.getShape(at);
				s = cut ? *cut : shape::Shape::whole();
			}
			it = now.emplace(at, s).first;
		}
		return it->second;
	};
	const auto ours = [&](v3s32 c) {
		const v3s16 at = nodeOf(c);
		const std::optional<shape::Shape> &s = read(at);
		return s && s->has(v3s16((s16)(c.X - at.X * S), (s16)(c.Y - at.Y * S), (s16)(c.Z - at.Z * S)));
	};
	const v3s32 aimed(node.X * S + aim.X, node.Y * S + aim.Y, node.Z * S + aim.Z);
	const std::vector<v3s32> bitten = notch::bite(aimed, face, tool->second.bite, THROUGH, ours);
	if (bitten.empty())
		err::fail(fell::errors::NothingLeft);
	std::map<v3s16, shape::Shape> left, taken;
	std::map<v3s16, u8> colours; // each node's param2, as it was: its species' colour
	for (const v3s32 &c : bitten) {
		const v3s16 at = nodeOf(c), in((s16)(c.X - at.X * S), (s16)(c.Y - at.Y * S), (s16)(c.Z - at.Z * S));
		left.try_emplace(at, *read(at)).first->second.set(in, false);
		taken[at].set(in, true);
		colours.try_emplace(at, map.getNode(at).param2);
	}
	for (const auto &[at, s] : left) {
		if (s.empty())
			map.removeNodeWithEvent(at);
		else
			map.setShape(at, s);
	}
	verbosestream << "fell: " << bitten.size() << " sixteenths chopped out of the tree at " << tree->foot << std::endl;
	// its chips: out of the notch, the axe going in
	breaking::Hit hit{ /*from*/ (v3f(aimed.X, aimed.Y, aimed.Z) + v3f(0.5f)) / (float)S - v3f(0.5f),
		/*dir*/ v3f(-face.X, -face.Y, -face.Z), /*speed*/ CHIPS_FLY, /*taken*/ {} };
	for (auto &[at, cells] : taken)
		hit.taken.push_back({ /*node*/ at, /*content*/ wood, /*param2*/ colours.at(at), /*cells*/ cells });
	o.hits.tell(hit);
	return judge(world, *tree, wood, notch::band(aimed.Y, tool->second.bite.high));
}

std::optional<Snap> Chops::judge(engine::World &world, const Trees::Tree &tree, content_t wood, std::pair<s32, s32> band) const
{
	Map &map = world.env->getMap();
	const workshop::Material *material = world.materials->get(wood);
	if (!material || !(material->tension > 0) || !(material->density > 0))
		throw BaseException("fell: " + world.nodes.get()->get(wood).name + " has no strength or weight to judge a trunk by");
	// what's there now, by world layer: its sixteenths over each layer counted, and those in the band kept
	struct Over
	{
		double cells = 0, x = 0, z = 0;
	};
	std::map<s32, Over> layers;
	std::map<s32, judge::Layer> left, grown;
	for (const auto &[rel, grew] : *tree.wood) {
		const v3s16 at = tree.foot + rel;
		bool valid;
		const MapNode m = map.getNode(at, &valid);
		const shape::Shape *cut = map.getShape(at);
		for (s32 y = 0; y < S; y++) {
			const s32 wy = at.Y * S + y;
			const bool banded = wy >= band.first && wy <= band.second;
			for (s32 z = 0; z < S; z++) {
				if (banded)
					for (u16 r = grew.row(y, z); r; r &= r - 1)
						grown[wy].push_back({ at.X * S + __builtin_ctz(r), at.Z * S + z });
				if (!valid || m.getContent() != wood)
					continue;
				u16 r = cut ? cut->row(y, z) : 0xFFFF;
				Over &o = layers[wy];
				for (; r; r &= r - 1) {
					const s32 wx = at.X * S + __builtin_ctz(r), wz = at.Z * S + z;
					o.cells++;
					o.x += wx + 0.5;
					o.z += wz + 0.5;
					if (banded)
						left[wy].push_back({ wx, wz });
				}
			}
		}
	}
	const double per_cell = material->density / shape::CELLS; // kg a sixteenth
	std::optional<Snap> out;
	double most = 0;
	for (s32 layer = band.first; layer <= band.second; layer++) {
		if (grown[layer].empty())
			continue;
		Over over;
		for (auto it = layers.upper_bound(layer); it != layers.end(); ++it) {
			over.cells += it->second.cells;
			over.x += it->second.x;
			over.z += it->second.z;
		}
		if (over.cells == 0)
			continue; // nothing over it to fall
		const judge::Load load{ over.cells * per_cell, over.x / over.cells, over.z / over.cells };
		const judge::Verdict v = judge::judge(left[layer], grown[layer], load, material->tension, workshop::SURFACE_G);
		verbosestream << "fell: the tree at " << tree.foot << " at layer " << layer << ": " << left[layer].size() << " of "
				<< grown[layer].size() << " sixteenths left, " << load.mass << " kg over, " << v.used * 100 << "% of its strength" << std::endl;
		if (v.snaps && v.used > most) {
			most = v.used;
			out = Snap{ tree, wood, layer, v.way_x, v.way_z };
		}
	}
	return out;
}

namespace {

std::optional<v3s16> vec(const Json::Value &v)
{
	if (!v.isArray() || v.size() != 3 || !v[0].isInt() || !v[1].isInt() || !v[2].isInt())
		return std::nullopt;
	return v3s16(v[0].asInt(), v[1].asInt(), v[2].asInt());
}

} // namespace

} // namespace fell
