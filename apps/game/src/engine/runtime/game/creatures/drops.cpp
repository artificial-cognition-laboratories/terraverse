// Terraverse: what a creature leaves where it dies (drops.h).
#include "src/engine/runtime/game/creatures/drops.h"

#include "src/engine/build/define/items/inventory.h"
#include "src/engine/build/define/items/itemdef.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/kinds/kinds.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <json/json.h>
#include <stdexcept>

namespace creatures::drops {

namespace {
constexpr int MOST = 64; // of one thing, from one creature
Drop one(const Json::Value &v, const IItemDefManager &items);
} // namespace

std::vector<Drop> read(const Json::Value &v, const IItemDefManager &items)
{
	std::vector<Drop> out;
	if (v.isNull())
		return out;
	if (!v.isArray())
		throw std::runtime_error("drops is a list, each { item, count, chance }");
	for (const Json::Value &d : v)
		out.push_back(one(d, items));
	return out;
}

void fall(ServerEnvironment &env, v3f at, const std::vector<Drop> &drops, Taken taken, std::mt19937 &random)
{
	for (const Drop &d : drops) {
		const bool clean = taken == Taken::Clean;
		if (!clean && std::uniform_real_distribution<float>(0, 1)(random) >= d.chance)
			continue;
		const u16 count = clean ? d.hi : std::uniform_int_distribution<int>(d.lo, d.hi)(random);
		spawnItem(env, at, ItemStack(d.item, count, 0, env.world().items.get()));
	}
}

std::optional<Fleece> fleece(const Json::Value &v, const IItemDefManager &items)
{
	if (v.isNull())
		return std::nullopt;
	if (!v.isObject() || !v["days"].isNumeric() || !(v["days"].asFloat() > 0))
		throw std::runtime_error("a fleece is { item, count, days }, days (over 0) how long it takes to grow back");
	Json::Value wool = v;
	wool.removeMember("days");
	return Fleece{ .wool = one(wool, items), .days = v["days"].asFloat() };
}

namespace {

Drop one(const Json::Value &v, const IItemDefManager &items)
{
	if (!v.isObject() || !v["item"].isString())
		throw std::runtime_error("a drop is { item, count, chance }");
	Drop d{ .item = v["item"].asString() };
	for (const std::string &field : v.getMemberNames())
		if (field != "item" && field != "count" && field != "chance")
			throw std::runtime_error("a drop has no \"" + field + "\": it's { item, count, chance }");
	if (!items.isKnown(d.item))
		throw std::runtime_error("it drops " + d.item + ", which there isn't");
	if (const Json::Value &n = v["count"]; !n.isNull()) {
		if (!n.isArray() || n.size() != 2 || !n[0].isInt() || !n[1].isInt() || n[0].asInt() < 1 || n[1].asInt() < n[0].asInt() || n[1].asInt() > MOST)
			throw std::runtime_error("a drop's count is [least, most], 1.." + std::to_string(MOST));
		d.lo = (u16)n[0].asInt();
		d.hi = (u16)n[1].asInt();
	}
	if (const Json::Value &c = v["chance"]; !c.isNull()) {
		if (!c.isNumeric() || !(c.asFloat() > 0 && c.asFloat() <= 1))
			throw std::runtime_error("a drop's chance is over 0, at most 1");
		d.chance = c.asFloat();
	}
	return d;
}

} // namespace

} // namespace creatures::drops
