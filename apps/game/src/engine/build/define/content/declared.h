// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a world's mods declare while they load (sprint 119): their blocks, items, plants, creatures and the media
// they draw from, as plain data. The engine registers it; how it arrives (the sidecar's payload, read and checked:
// server/runtime/mods/sidecar/content.h) is the server's.
#pragma once

#include "library/universe/arms/src/kinds.h"
#include "src/engine/runtime/game/magic/spell.h"
#include "library/universe/form/voxels/voxels.h"
#include "src/engine/runtime/sim/machines/workshop/design.h"
#include "src/engine/build/define/items/moving.h"
#include "src/engine/build/define/items/part.h"
#include "src/engine/build/define/items/worn.h"
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace engine {

// What the mods declared while they loaded. Sealed: a restarted sidecar must declare
// the same, or its new content waits for a restart.
struct Content {
	struct Block {
		std::string name, description;
		std::array<std::string, 6> tiles;  // top, bottom, right, left, back, front: media names
		std::string matter;
		double share;
		std::optional<arms::Burst> charge; // what it goes off as, if it's a charge (sprint 154)
		int light = 0;                // 0–14 it shines (sprint 189)
		// its shape in sixteenths, [x1, y1, z1, x2, y2, z2], when it isn't a cube: boxes standing as placed, or mounted
		// (one each on a floor, against a wall at x = 0, hung from a ceiling)
		using Box = std::array<double, 6>;
		std::vector<Box> fixed;
		std::optional<std::array<Box, 3>> mounted; // floor, wall, ceiling
		bool solid = true;
		bool grain = false; // it lies along x, y or z (a log, a beam): its top and bottom faces its ends (sprint 197)
		// a door (sprint 199): used, it turns a quarter about its box's left end (its twin, hinged at the right, is made
		// beside it); and two tall, its upper half's tiles, the upper made beside it too (server/runtime/mods/mods.cpp)
		bool swings = false;
		std::optional<std::array<std::string, 6>> upper;
		std::optional<std::string> icon; // a media name
		std::optional<std::string> aura; // an effect worn while it's held (sprint 189)
		// made from a shape (sprint 200): its mesh (a media name, an .obj terra made), drawn facing whoever placed it,
		// coloured from its tiles; its one fixed box what's filled
		std::optional<std::string> mesh;
		// a station (sprint 200, engine/runtime/game/stations): what it opens when used; "crafting", a bench
		std::optional<std::string> station;
		// what it turns into used, and its twin placed high (sprint 201: a trapdoor's, a gate's; terra makes the
		// twins as blocks of their own), whether it opens away from who opens it; and a twin's block, which it drops
		// and is hidden behind in the catalogue
		std::optional<std::string> toggles, high, twin_of;
		bool away = false;
		u16 storage = 0; // a store's own slots (sprint 201): a chest's 27; 0 for none
		// A big piece (sprint 201): its other blocks, each its offset from this one as placed facing 0 (x right, y
		// up, z away from whoever placed it); or, for one of those, the piece's block and where it is from it.
		struct Piece {
			std::string name;
			std::array<s16, 3> offset{};
		};
		std::vector<Piece> pieces;
		std::optional<Piece> piece; // (its name: the piece's block)
		std::optional<std::string> mount; // "wall" or "ceiling": where it may be put; none for anywhere
		// Joining its neighbours (sprint 201): its group, and its sixteen ways (none: others only join it)
		struct Connects {
			std::string to;
			std::vector<std::string> ways;
		};
		std::optional<Connects> connects;
		bool climbable = false; // a ladder's: a body goes up it (sprint 201)
		u8 seat = 0;            // sat on (sprint 201): its seat's height, sixteenths; 0 for none
		bool bed = false;       // lain in (sprint 201): where its sleeper wakes, and sleeps the night through
		std::vector<std::string> tags; // what it is among others (sprint 201): its groups, a recipe's "group:x"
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
		std::optional<std::string> of;   // what it's made of (gear.json): "bronze"; steel if it doesn't say (sprint 203)
		std::optional<Part> part;
		std::optional<workshop::Design> design; // what placing it stands there
		std::optional<arms::Gun> gun;             // what it is as arms (sprint 154)
		std::vector<moving::Piece> moving;        // its moving parts, its body the first (sprint 208); none: all one
		std::optional<arms::Grenade> grenade;
		std::optional<arms::Detonator> detonator;
		std::optional<arms::Spout> spout;         // what it pours (sprint 189)
		std::optional<magic::Spell> spell;        // what casting it does (sprint 184)
		std::optional<std::string> aura;          // an effect worn while it's held
		int wear = 0;      // the slot it's worn in (of worn::SLOTS, from 1), 0 if it isn't (sprint 196)
		std::vector<worn::Piece> fitted; // what it is on the body, worn (sprint 205)
		std::optional<std::string> armour; // how it's made (armour.json: "mail"), of `of`: what it stops; none: clothes
		bool drink = false; // right-clicked in hand, it's drunk (sprint 196)
		std::string imbue_element; // a blade imbued: each melee blow also does imbue_harm of this element ("" for none)
		float imbue_harm = 0;
		std::vector<std::string> tags; // what it is among others (sprint 201): its groups, a recipe's "group:x"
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
	// A crafting recipe (sprint 200): what it makes ("name count"), and what goes in the grid, row by row, `width`
	// across ("" an empty slot), or in any slots when it's shapeless. Made into the engine's craft definitions.
	struct Recipe {
		std::string output;
		u32 width = 0;
		std::vector<std::string> items;
		bool shapeless = false;
		std::vector<std::string> tools; // of the items, those it's made with: kept, worn by a use (sprint 204)
	};
	std::vector<Recipe> recipes;
	// What a kiln or a furnace makes of a thing (sprint 201), and what burns in them: firing/firing.h.
	struct Firing {
		std::string oven, from, output; // "kiln" | "furnace"; a thing or "group:x"; "name count"
		float seconds = 0;
	};
	std::vector<Firing> firings;
	struct Fuel {
		std::string from;
		float seconds = 0;
	};
	std::vector<Fuel> fuels;
};

} // namespace engine
