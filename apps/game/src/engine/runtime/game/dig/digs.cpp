// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/wear/wear.h"
#include "src/engine/runtime/game/dig/digs.h"

#include "src/engine/engine.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/sim/pile/piles.h"
#include "src/engine/platform/base/gamedef.h"
#include "src/engine/build/define/defs.h"
#include "src/engine/build/define/forms/forms.h"
#include "src/engine/runtime/game/dig/turf.h"
#include "src/engine/runtime/game/interact/interact.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/platform/util/text/string.h"
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace dig {

namespace {
using defs::need;
// The node's sixteenths as they stand: its cut shape, else whole.
shape::Shape shapeAt(Map &map, v3s16 p);
// Cells of `cell` sixteenths a side a second, for `litres` a second: the pace is the tool's, the
// grain only how it's cut up.
f32 cellsPerSecond(f32 litres, s32 cell);
// Each form's shape as written, by its kind.
constexpr const char *SHAPES[] = { "bore", "flatten", "cell", "box", "round" };
// A form's shape, as written; none if it's none of them.
std::optional<earthwork::Kind> kindOf(const std::string &v);
} // namespace

std::unique_ptr<Digs> Digs::boot(engine::World &world, const Json::Value &table, const forms::Forms &tool_forms)
{
	auto d = std::unique_ptr<Digs>(new Digs(tool_forms));
	IWritableItemDefManager *idef = world.items.get();
	const Json::Value &tools = need(table, "tools", "digs.json");
	for (const std::string &name : tools.getMemberNames()) {
		const Json::Value &t = tools[name];
		if (!tool_forms.has(name))
			throw std::invalid_argument("tools: no form \"" + name + "\" (forms.json)");
		Tool &tool = d->m_tools[name];
		for (const Json::Value &g : need(t, "moves", name))
			tool.moves.push_back(g.asString());
		tool.bite = need(t, "bite", name).asInt();
		tool.cell = need(t, "cell", name).asInt();
		const f32 litres = need(t, "litres", name).asFloat();
		if (!(litres > 0))
			throw std::invalid_argument(name + ": litres is how much it moves a second, more than none");
		if (tool.bite < 1 || tool.cell < 1 || tool.cell > shape::STEPS || shape::STEPS % tool.cell != 0)
			throw std::invalid_argument(name + ": bite is sixteenths a swing takes, at least 1; cell, 1, 2, 4, 8 or 16");
		tool.rate = cellsPerSecond(litres, tool.cell);
	}
	for (const Json::Value &o : need(table, "operations", "digs.json")) {
		Operation op{ need(o, "id", "an operation").asString(), need(o, "name", "an operation").asString(), {} };
		const std::optional<earthwork::Kind> kind = kindOf(need(o, "shape", op.id).asString());
		if (!kind)
			throw std::invalid_argument(op.id + ": shape is bore, flatten, cell, box or round");
		op.kind = *kind;
		for (const Json::Value &z : need(o, "sizes", op.id)) {
			const std::string where = op.id + "'s size";
			Size size{ need(z, "id", where).asString(), need(z, "name", where).asString(),
				{ need(z, "along", where).asInt(), need(z, "across", where).asInt(), need(z, "deep", where).asInt() } };
			if (size.size.along < 1 || size.size.along > MOST || size.size.across < 1 || size.size.across > MOST ||
					size.size.deep < 1 || size.size.deep > MOST)
				throw std::invalid_argument(where + " " + size.id + ": along, across and deep are 1..128 sixteenths");
			op.sizes.push_back(size);
		}
		if (op.sizes.empty())
			throw std::invalid_argument(op.id + " has no sizes");
		d->m_operations.push_back(op);
	}
	if (d->m_operations.empty())
		throw std::invalid_argument("digs.json has no operations");
	const Json::Value &scoop = need(table, "scoop", "digs.json");
	d->m_scoop = need(scoop, "name", "scoop").asString();
	idef->registerItem(defs::item(d->m_scoop, need(scoop, "item", "scoop")));
	return d;
}

void Digs::tell(engine::World &world, RemotePlayer *player) const
{
	Json::Value v;
	v["tools"] = Json::Value(Json::objectValue); // (there, if empty: a world with no digging tools)
	// (by item, every tool of each form: what the client knows a held thing by)
	for (const auto &[form, tool] : m_tools)
		for (const std::string &name : m_tool_forms.items(*world.items.get(), form)) {
			for (const std::string &g : tool.moves)
				v["tools"][name]["moves"].append(g);
			v["tools"][name]["cell"] = tool.cell;
			v["tools"][name]["rate"] = tool.rate * m_tool_forms.pace(world.items.get()->get(name)); // as its material digs (sprint 204)
		}
	v["operations"] = Json::Value(Json::arrayValue);
	for (const Operation &o : m_operations) {
		Json::Value op;
		op["id"] = o.id;
		op["name"] = o.name;
		op["shape"] = SHAPES[(size_t)o.kind];
		for (const Size &z : o.sizes) {
			Json::Value size;
			size["id"] = z.id;
			size["name"] = z.name;
			size["along"] = z.size.along;
			size["across"] = z.size.across;
			size["deep"] = z.size.deep;
			op["sizes"].append(size);
		}
		v["operations"].append(op);
	}
	const auto c = m_chosen.find(player->getName());
	if (c == m_chosen.end()) {
		v["chosen"] = Json::Value();
	} else {
		v["chosen"]["operation"] = m_operations[c->second.first].id;
		v["chosen"]["size"] = m_operations[c->second.first].sizes[c->second.second].id;
	}
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "";
	world.people.ui(player, "dig", Json::writeString(writer, v));
}

void Digs::choose(engine::World &world, RemotePlayer *player, const Json::Value &payload)
{
	const std::string who = player->getName();
	if (payload.isNull()) {
		m_chosen.erase(who);
		return tell(world, player);
	}
	if (!payload.isObject() || !payload["operation"].isString() || !payload["size"].isString()) {
		warningstream << "dig: " << who << " chose an operation that isn't { operation, size }" << std::endl;
		return;
	}
	for (size_t o = 0; o < m_operations.size(); o++)
		for (size_t z = 0; o < m_operations.size() && z < m_operations[o].sizes.size(); z++)
			if (m_operations[o].id == payload["operation"].asString() && m_operations[o].sizes[z].id == payload["size"].asString()) {
				m_chosen[who] = { o, z };
				return tell(world, player);
			}
	warningstream << "dig: " << who << " chose " << payload["operation"].asString() << " " << payload["size"].asString()
			<< ", which isn't an operation" << std::endl;
}

void Digs::take(engine::World &world, PlayerSAO *who, const Json::Value &payload)
{
	const std::string name = who->getPlayer()->getName();
	const auto [op, size] = chosen(name);
	if (op.kind == earthwork::Kind::Bore || op.kind == earthwork::Kind::Flatten) // a brush: a cell at a time
		return bore(world, who, payload["cell"], size.size);
	const auto vec = [](const Json::Value &v) -> std::optional<v3s32> {
		if (!v.isArray() || v.size() != 3 || !v[0].isInt() || !v[1].isInt() || !v[2].isInt())
			return std::nullopt;
		return v3s32(v[0].asInt(), v[1].asInt(), v[2].asInt());
	};
	const std::optional<v3s32> lo = vec(payload["min"]), hi = vec(payload["max"]);
	if (!lo || !hi) {
		warningstream << "dig: " << name << " dug something that isn't { min, max }" << std::endl;
		return;
	}
	const earthwork::Target target{ *lo, *hi, op.kind };
	if (!earthwork::fits(target, size.size)) {
		warningstream << "dig: " << name << " dug a box that isn't their " << op.id << " " << size.id << std::endl;
		return;
	}
	const v3f middle = v3f(lo->X + hi->X + 1, lo->Y + hi->Y + 1, lo->Z + hi->Z + 1) / (2.0f * shape::STEPS) * BS;
	if (who->getEyePosition().getDistanceFrom(middle) > REACH * BS) {
		warningstream << "dig: " << name << " dug out of reach, at " << *lo << std::endl;
		return;
	}
	const Tool *tool = held(world, who);
	if (!tool)
		return refuse(world, who, "Hold a shovel to dig.");
	// a swing's worth of it, the highest first
	Shapes shapes;
	excavate(world, who, earthwork::bite(target, tool->bite, [&](s32 x, s32 z) {
		return surface(world, shapes, x, z, target.max.Y);
	}));
	wear::use(world, *who);
}

std::pair<const Digs::Operation &, const Digs::Size &> Digs::chosen(const std::string &player) const
{
	const auto c = m_chosen.find(player);
	const auto [o, z] = c == m_chosen.end() ? std::pair<size_t, size_t>(0, 0) : c->second;
	return { m_operations[o], m_operations[o].sizes[z] };
}

void Digs::excavate(engine::World &world, PlayerSAO *who, const std::vector<earthwork::Column> &columns)
{
	Map &map = world.env->getMap();
	const auto blockOf = [](s32 c) { return (s16)(c >> 4); }; // sixteenths to their block (floor)
	// each block it reaches, smoothed ground made cut as it looks first, so it's dug as it's seen
	std::map<v3s16, shape::Shape> cut;
	for (const earthwork::Column &c : columns)
		for (s32 y = c.bed; y < c.top; y += shape::STEPS - ((y & 15)))
			cut.emplace(v3s16(blockOf(c.x), blockOf(y), blockOf(c.z)), shape::Shape());
	for (auto it = cut.begin(); it != cut.end();) {
		if (!moves(world, it->first)) {
			it = cut.erase(it);
			continue;
		}
		map.settleGround(it->first);
		++it;
	}
	for (auto &[p, s] : cut)
		s = shapeAt(map, p);
	// what's settled into the block over the top of what was looked at
	for (const earthwork::Column &c : columns)
		for (s32 y = c.bed; y < c.top; y++) {
			const v3s16 p(blockOf(c.x), blockOf(y), blockOf(c.z));
			if (!cut.count(p) && moves(world, p))
				cut[p] = shapeAt(map, p);
			const auto in = cut.find(p);
			if (in != cut.end())
				in->second.set(v3s16(c.x & 15, y & 15, c.z & 15), false);
		}
	// what came off, soil by soil, counted to the sixteenth
	for (const auto &[p, s] : cut) {
		const shape::Shape before = shapeAt(map, p);
		const int cells = (int)(before.count() - s.count());
		if (cells == 0)
			continue;
		const ItemStack soil = scoopOf(world, p);
		const MapNode was = map.getNode(p);
		if (s.empty())
			map.removeNodeWithEvent(p);
		else {
			// dug into, turf's the soil under it (its kind changed, its shape's set again)
			const MapNode under = map.getNode(p - v3s16(0, 1, 0));
			if (const std::optional<MapNode> bare = turf::bared({ was, world.nodes.get()->get(was).groups },
						{ under, world.nodes.get()->get(under).groups }))
				map.addNodeWithEvent(p, *bare, false);
			map.keepShape(p, s);
		}
		if (world.piles)
			world.piles->changed(p, was); // what's round it holds its shape, and settles as it can
		m_carried.put(world, who, soil, cells);
	}
}

void Digs::bore(engine::World &world, PlayerSAO *who, const Json::Value &at, const earthwork::Size &size)
{
	const std::string name = who->getPlayer()->getName();
	const Tool *tool = held(world, who);
	if (!tool)
		return refuse(world, who, "Hold a shovel to dig.");
	const s32 cell = tool->cell;
	if (!at.isArray() || at.size() != 3 || !at[0].isInt() || !at[1].isInt() || !at[2].isInt() ||
			at[0].asInt() % cell || at[1].asInt() % cell || at[2].asInt() % cell) {
		warningstream << "dig: " << name << " bored something that isn't { cell }, on the tool's grid" << std::endl;
		return;
	}
	const v3s32 c(at[0].asInt(), at[1].asInt(), at[2].asInt());
	const v3s16 p(c.X >> 4, c.Y >> 4, c.Z >> 4);
	// their client cut it already (predicted): a cell refused is put back as it is here
	const auto refused = [&]() { retell(world.env->getMap(), p); };
	// within the bore's reach of their eyes, a cell's slack
	const v3f eye = who->getEyePosition() / BS * shape::STEPS + v3f(8, 8, 8);
	if ((v3f(c.X, c.Y, c.Z) + v3f(cell, cell, cell) / 2.0f - eye).getLength() > size.along + size.across / 2.0f + cell) {
		warningstream << "dig: " << name << " bored out of reach, at " << c << std::endl;
		return refused();
	}
	ItemStack selected, hand;
	const f32 rate = tool->rate * m_tool_forms.pace(world.items.get()->get(who->getWieldedItem(&selected, &hand).name));
	// no faster than the tool: a little to spare for the network's bunching
	const auto now = std::chrono::steady_clock::now();
	Pace &pace = m_pace[name];
	pace.owed = std::min<f32>(pace.owed + std::chrono::duration<f32>(now - pace.at).count() * rate, BURST);
	pace.at = now;
	if (pace.owed < 1)
		return refused();
	pace.owed -= 1;
	if (!moves(world, p))
		return refused();
	std::vector<earthwork::Column> columns;
	for (s32 z = c.Z; z < c.Z + cell; z++)
		for (s32 x = c.X; x < c.X + cell; x++)
			columns.push_back({ x, z, c.Y, c.Y + cell });
	excavate(world, who, columns);
	// (a brush's cell is that much of a block)
	wear::use(world, *who, (double)(cell * cell * cell) / (shape::STEPS * shape::STEPS * shape::STEPS));
}

s32 Digs::surface(engine::World &world, Shapes &shapes, s32 x, s32 z, s32 near)
{
	return earthwork::surface(x, z, near, [&](v3s32 c) { return solid(world, shapes, c); }).value_or(near);
}

bool Digs::solid(engine::World &world, Shapes &shapes, v3s32 c)
{
	Map &map = world.env->getMap();
	const v3s16 p(c.X >> 4, c.Y >> 4, c.Z >> 4);
	auto known = shapes.find(p);
	if (known == shapes.end()) {
		bool valid;
		const MapNode n = map.getNode(p, &valid);
		known = shapes.emplace(p, !valid || world.nodes.get()->get(n).buildable_to ? std::nullopt :
				std::optional<std::optional<shape::Shape>>(map.solidShape(p))).first;
	}
	if (!known->second)
		return false;
	const std::optional<shape::Shape> &s = *known->second;
	return !s || s->has(v3s16(c.X & 15, c.Y & 15, c.Z & 15));
}

const Digs::Tool *Digs::held(engine::World &world, PlayerSAO *who) const
{
	ItemStack selected, hand;
	const std::optional<std::string> form = m_tool_forms.of(world.items.get()->get(who->getWieldedItem(&selected, &hand).name));
	auto it = form ? m_tools.find(*form) : m_tools.end();
	return it == m_tools.end() ? nullptr : &it->second;
}

bool Digs::moves(engine::World &world, v3s16 p) const
{
	const ContentFeatures &f = world.nodes.get()->get(world.env->getMap().getNode(p));
	for (const auto &[name, tool] : m_tools)
		for (const std::string &g : tool.moves)
			if (f.groups.count(g))
				return true;
	return false;
}

ItemStack Digs::scoopOf(engine::World &world, v3s16 p) const
{
	const MapNode n = world.env->getMap().getNode(p);
	const ContentFeatures &f = world.nodes.get()->get(n);
	ItemStack s;
	s.name = m_scoop;
	s.count = 1;
	s.metadata.setString("soil", f.name);
	s.metadata.setString("param2", std::to_string(n.param2));
	const std::string &called = world.items.get()->get(f.name).description;
	s.metadata.setString("description", "Scoop of " + lowercase(called.empty() ? f.name : called));
	return s;
}

void Digs::refuse(engine::World &world, PlayerSAO *who, const std::string &why)
{
	world.people.notify(who->getPlayer()->getName(), why);
}

void Digs::retell(Map &map, v3s16 p)
{
	// (as events, not the block sent again: that's a no-op to a client that has it, and stale behind its
	// later predictions; the node, then its shape, or that it's whole)
	MapEditEvent node;
	node.type = MEET_SWAPNODE;
	node.p = p;
	node.n = map.getNode(p);
	node.modified_blocks.push_back(getNodeBlockPos(p));
	map.dispatchEvent(node);
	if (node.n.getContent() == CONTENT_AIR)
		return;
	MapEditEvent shape = node;
	shape.type = MEET_SHAPE;
	map.dispatchEvent(shape);
}

namespace {
shape::Shape shapeAt(Map &map, v3s16 p)
{
	const shape::Shape *s = map.getShape(p);
	return s ? *s : shape::Shape::whole();
}

f32 cellsPerSecond(f32 litres, s32 cell)
{
	constexpr f32 NODE_LITRES = 1000; // a node's a cubic metre
	return litres / NODE_LITRES * shape::CELLS / (f32)(cell * cell * cell);
}

std::optional<earthwork::Kind> kindOf(const std::string &v)
{
	for (size_t k = 0; k < std::size(SHAPES); k++)
		if (v == SHAPES[k])
			return (earthwork::Kind)k;
	return std::nullopt;
}
} // namespace

} // namespace dig
