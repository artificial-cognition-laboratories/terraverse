// Terraverse: creatures in the world (sprints 177). A species is a mod's (content.creatures: the faunagen lab's
// specimen); a creature is an entity of kind core:creature, of a species and a seed of its own, which the server
// moves (it stands, wanders, runs from what hurt it; its health by its size) and every client poses, by how it
// moves, as the faunagen lab does: its object carries its whole body (the specimen as a line), so a client needs no
// table. An egg of each species (<name>_egg) hatches one where it's placed.
#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/server/app/mods/sidecar/content.h"
#include "src/server/game/creatures/spawn.h"
#include "src/server/game/creatures/temper.h"
#include "src/shared/game/creatures/specimen.h"
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

class EntityKind;
class EntitySAO;
class Server;
class ServerEnvironment;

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

// A species: its body (the lab's specimen), its temper and where it lives.
struct Species
{
	Specimen body;
	Temper temper;
	Lives lives;
};

// How one came to be: from an egg (it stays), or found wild (it goes once no one's near).
enum class Origin : uint8_t { Egg, Wild };

class Creatures
{
public:
	// The species the mods declared, read, each with its egg registered (in the creative inventory's nature). Throws
	// BaseException naming one that isn't whole, or an egg whose name is taken.
	static std::unique_ptr<Creatures> boot(Server *server, const std::vector<sidecar::Content::Creature> &declared);

	// The species an item hatches, if it's an egg.
	std::optional<std::string> hatches(const std::string &item) const;
	// A species by name; null for one there's none of (its mod gone).
	const Species *species(const std::string &name) const;
	// A new one of `species` standing at `feet` (BS), facing `heading` (radians, 0 along +z, a quarter turn +x), a
	// seed of its own. Null if it couldn't be added.
	static EntitySAO *hatch(ServerEnvironment &env, const std::string &species, v3f feet, float heading, Origin origin);

	// The body one of a species with a seed has: the species' own individual, moved by its seed.
	static Specimen body(const Specimen &species, uint32_t seed);

private:
	Creatures(Server *server, std::map<std::string, Species> species) :
			m_species(std::move(species)), spawner({ /* server */ server, /* species */ m_species })
	{}

	std::map<std::string, Species> m_species; // by name ("fauna:deer")

public:
	Spawner spawner; // the species found wild about players
};

} // namespace creatures
