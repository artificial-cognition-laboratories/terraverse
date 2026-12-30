// Terraverse: creatures in the world (sprints 177). A species is a mod's (content.creatures: the faunagen lab's
// specimen); a creature is an entity of kind core:creature, of a species and a seed of its own, which the server
// moves (it stands, wanders, runs from what hurt it; its health by its size) and every client poses, by how it
// moves, as the faunagen lab does: its object carries its whole body (the specimen as a line), so a client needs no
// table. An egg of each species (<name>_egg) hatches one where it's placed.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/build/define/content/declared.h"
#include "src/engine/runtime/game/creatures/drops.h"
#include "src/engine/runtime/game/creatures/spawn.h"
#include "src/engine/runtime/game/creatures/temper.h"
#include "src/engine/runtime/game/creatures/specimen.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

typedef u16 session_t;
class EntityKind;
class EntitySAO;
class ServerEnvironment;
namespace engine { struct World; }

namespace creatures {

// Its entity's name.
constexpr char KIND[] = "core:creature";

// One, for an entity of that name to be.
std::unique_ptr<EntityKind> make();

// Where a species is found wild (sprint 182): the biomes it lives in, in the light, or anywhere in the dark; and
// how many come together.
struct Lives
{
	std::set<std::string> biomes; // terragen's names ("forest"); none: it isn't found wild
	bool dark = false;            // it comes out in the dark (night, caves), wherever that is
	int lo = 1, hi = 1;           // a group's size
};

// A species: its body (the lab's specimen), its temper, where it lives and what it leaves.
struct Species
{
	Specimen body;
	Temper temper;
	Lives lives;
	std::vector<Drop> drops;
	std::optional<drops::Fleece> fleece; // what shears take off it, alive
};

// How one came to be: from an egg (it stays), found wild (it goes once no one's near), or a mod's (it stays).
enum class Origin : uint8_t { Egg, Wild, Mod };

// One to hatch: its species, where its feet stand (BS), which way it faces (radians, 0 along +z, a quarter turn
// +x), how it came to be, a mod's genes over the species' own, and a mod's health for it over its size's (a boss).
struct Hatching
{
	std::string species;
	v3f feet;
	float heading = 0;
	Origin origin = Origin::Mod;
	std::map<std::string, float> genes = {};
	std::optional<u16> health = std::nullopt;
	std::optional<u32> seed = std::nullopt; // which one of them, and what it does by chance: the same again. None: any
};

// What a mod has one do (sprint 185), over its own temper: go after something, go somewhere, stand, or be itself.
struct Goal
{
	enum class Kind : uint8_t { Free, Chase, Go, Hold };
	Kind kind = Kind::Free;
	u16 target = 0;   // Chase: the object it's after
	v3f to;           // Go: where (BS, its feet)
	bool breaks = false; // it strikes a block in its way until it gives
	float pace = 0.9f;   // Chase, Go: how fast, of its top speed
};

// What mods are told of one, as it happens (server/game/modapi/bodies.h).
struct Heard
{
	// by: the object that did it, 0 for none; part: where a shot struck, "" for no shot
	std::function<void(u16 id, u16 hp, s32 damage, u16 by, const std::string &part)> hurt;
	std::function<void(u16 id, u16 by)> died;
	std::function<void(u16 id, v3s16 p, const std::string &block)> broke;
};

// One's goal set, if it's a creature. False if it isn't.
bool drive(EntitySAO &self, const Goal &goal);
// Its species ("fauna:deer"), and its genes by id, if it's a creature.
std::optional<std::string> speciesOf(EntitySAO &self);
std::optional<std::map<std::string, float>> genesOf(EntitySAO &self);

class Creatures
{
public:
	// The species the mods declared, read, each with its egg registered (in the creative inventory's nature). Throws
	// BaseException naming one that isn't whole, or an egg whose name is taken.
	// `heard`: what mods are told of them.
	static std::unique_ptr<Creatures> boot(engine::World &world, const std::vector<engine::Content::Creature> &declared, Heard heard);

	// The species an item hatches, if it's an egg.
	std::optional<std::string> hatches(const std::string &item) const;
	// A species by name; null for one there's none of (its mod gone).
	const Species *species(const std::string &name) const;
	// A new one, a seed of its own. Null if it couldn't be added.
	static EntitySAO *hatch(ServerEnvironment &env, const Hatching &h);

	// The body one of a species with a seed has: the species' own individual, moved by its seed.
	static Specimen body(const Specimen &species, uint32_t seed);

private:
	Creatures(engine::World &world, std::map<std::string, Species> species, Heard heard) :
			m_species(std::move(species)), spawner({ /* world */ world, /* species */ m_species }), heard(std::move(heard))
	{}

	std::map<std::string, Species> m_species; // by name ("fauna:deer")

public:
	Spawner spawner; // the species found wild about players
	const Heard heard; // what mods hear of them (server/game/modapi)
};

} // namespace creatures
