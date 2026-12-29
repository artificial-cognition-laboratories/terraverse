// Terraverse: what a creature leaves where it dies (sprint 203): its hide, its wool, its bones. A species says
// (`drops`), and the engine lets them fall. One a mod's game put there leaves nothing: what its kills give is that
// game's to say (a round of Holdout isn't a hunt).
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <optional>
#include <random>
#include <string>
#include <vector>

class IItemDefManager;
class ServerEnvironment;
namespace Json { class Value; }

namespace creatures {

struct Drop
{
	std::string item;
	u16 lo = 1, hi = 1; // how many
	float chance = 1;   // that it leaves any
};

namespace drops {

// A species' `drops`, [{ item, count?: [least, most], chance? }]; none for null. Throws std::runtime_error naming
// what isn't so: an item there isn't among them.
std::vector<Drop> read(const Json::Value &v, const IItemDefManager &items);
// How it was taken: torn or hacked, it leaves what it happens to; by a knife (sprint 204), all it has.
enum class Taken { Rough, Clean };
// They fall at `at` (nodes).
void fall(ServerEnvironment &env, v3f at, const std::vector<Drop> &drops, Taken taken, std::mt19937 &random);

/*
	What's shorn off a living one (sprint 204): a species' `fleece`, { item, count?: [least, most], days }, grown back
	in that many of the world's days.
*/
struct Fleece
{
	Drop wool;
	float days = 0;
};
std::optional<Fleece> fleece(const Json::Value &v, const IItemDefManager &items);

} // namespace drops

} // namespace creatures
