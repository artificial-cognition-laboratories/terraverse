// What TypeScript mods declare while they load (sprint 119): their blocks, their items and
// the media both draw from, as the sidecar sends it once, read here into a strict shape.
#pragma once

#include "library/universe/arms/src/kinds.h"
#include "src/engine/runtime/game/magic/spell.h"
#include "library/universe/form/voxels/voxels.h"
#include "src/engine/runtime/sim/machines/workshop/design.h"
#include "src/engine/build/define/items/part.h"
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace sidecar {

namespace mp { class Value; }

// What the mods declared while they loaded. Sealed: a restarted sidecar must declare
// the same, or its new content waits for a restart.
struct Content {
	struct Block {
		std::string name, description;
		std::array<std::string, 6> tiles;  // top, bottom, right, left, back, front: media names
		std::string matter;
		double share;
		std::optional<double> charge; // J it goes off with, if it's a charge (sprint 154)
		int light = 0;                // 0–14 it shines (sprint 189)
		// its shape in sixteenths, [x1, y1, z1, x2, y2, z2], when it isn't a cube: boxes standing as placed, or mounted
		// (one each on a floor, against a wall at x = 0, hung from a ceiling)
		using Box = std::array<double, 6>;
		std::vector<Box> fixed;
		std::optional<std::array<Box, 3>> mounted; // floor, wall, ceiling
		bool solid = true;
		std::optional<std::string> icon; // a media name
		std::optional<std::string> aura; // an effect worn while it's held (sprint 189)
	};
	// A hand-sized thing: its icon (a media name) is drawn in the inventory; in the hand, its
	// voxels if it has them (a mod's shape), or else the icon extruded.
	// What an item is as a machine's part (sprint 142), as the mod said it: kg; the substance of
	// each of its voxels' colours; its engine (W, rpm); its seat (sixteenths from its grid's
	// corner, the machine's axes).
	struct Part {
		float mass;
		std::vector<std::string> matter;
		std::optional<parts::Part::Engine> engine;
		std::optional<v3f> seat;
		bool propeller = false;
		std::optional<float> jet; // N
	};
	struct Item {
		std::string name, description, icon;
		std::optional<voxels::Voxels> voxels;
		bool tool = false;   // held one at a time, listed with the tools
		std::optional<std::string> form; // the hand tool it is (forms.json): an axe, a saw
		std::optional<Part> part;
		std::optional<workshop::Design> design; // what placing it stands there
		std::optional<arms::Gun> gun;             // what it is as arms (sprint 154)
		std::optional<arms::Grenade> grenade;
		std::optional<arms::Detonator> detonator;
		std::optional<arms::Spout> spout;         // what it pours (sprint 189)
		std::optional<magic::Spell> spell;        // what casting it does (sprint 184)
		std::optional<std::string> aura;          // an effect worn while it's held
	};
	struct Media {
		std::string name, path;
	};
	// A plant species (sprint 176): its id ("flora:veabroupea") and its lineage as JSON text, read at the
	// species seam (src/engine/build/define/species) when the world takes it
	struct Plant {
		std::string name, json;
	};
	std::vector<Block> blocks;
	std::vector<Item> items;
	std::vector<Media> media;
	std::vector<Plant> plants;
	// A creature species (sprint 177): its id ("fauna:deer") and the faunagen lab's specimen as JSON text, read by
	// server/game/creatures when the world takes it
	struct Creature {
		std::string name, json;
	};
	std::vector<Creature> creatures;
	// An effect made of voxels (sprint 183): its name ("magic:frost_nova") and its definition as JSON, read by
	// library/render/effects when the world takes it
	struct Effect {
		std::string name, json;
	};
	std::vector<Effect> effects;
};

namespace content {

// The sidecar's content payload, protocol checked. Throws Error saying what isn't right.
Content read(const mp::Value &payload);

// What a restarted sidecar's content must match: its declarations, in order.
std::string fingerprint(const Content &content);

} // namespace content

} // namespace sidecar
