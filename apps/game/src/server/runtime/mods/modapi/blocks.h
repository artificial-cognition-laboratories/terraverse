// The world's blocks as mods read and write them: what's at a place, building (set, fill, replace),
// finding, asking for land to be made, and guards on areas. Positions are blocks, each on the
// world (body) the call names: one on another is refused WRONG_WORLD, and land nobody has been to
// isn't made yet (NOT_MADE) until a mod asks for it (world.emerge).
//
// Guards are data, not functions: the sidecar runs between steps, and a dig can't wait on it. A
// guard says who may break and who may place in its area, and the reason a player is shown. It
// holds players only: a blast or a falling block goes where it goes.
#pragma once

#include "src/server/runtime/mods/sidecar/handlers.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include "library/platform/base/irr_aabb3d.h"
#include <functional>
#include <map>
#include <optional>
#include <string>

class Server;
class PlayerSAO;
struct MapNode;

namespace modapi {

class Blocks {
public:
	struct Opts {
		Server &server;
		sidecar::Outbox &outbox;
	};
	explicit Blocks(Opts o);

	sidecar::Entries calls();

	enum class Action : u8 { Break, Place };
	// Why `who` (null: the world itself) may not do this at p, or none if they may.
	std::optional<std::string> refuses(Action action, PlayerSAO *who, v3s16 p) const;
	// What happened, for the mods listening: a block placed or broken, by someone or not.
	void placed(v3s16 p, const std::string &block, const std::string &player);
	void broken(v3s16 p, const std::string &block, const std::string &player);

	// The world (a body's id) a block is on; "world" where the world isn't a planet.
	std::string worldOf(v3s16 p) const;
	// p, checked to be on `world`. Refuses WRONG_WORLD.
	v3s16 on(const std::string &world, v3s16 p) const;
	// An area of `world`, from six numbers from i on. Refuses WRONG_WORLD, AREA_TOO_LARGE.
	core::aabbox3d<s16> area(const std::string &world, const sidecar::Args &a, size_t i) const;
	// The same, between two corners.
	core::aabbox3d<s16> area(const std::string &world, v3s16 a, v3s16 b) const;
	// A block's content by name ("air" too). Refuses BLOCK_UNDECLARED.
	u16 contentOf(const std::string &name) const;
	// Whether every map block over an area is made (loaded, or loaded from disk now).
	bool made(const core::aabbox3d<s16> &area) const;
	// Sets a made area at once (Map::setNodes: lit once, one map event for it all): `at` is a place's new
	// node, or nothing to leave it. Refuses NOT_MADE when some of it isn't made.
	void write(const core::aabbox3d<s16> &area, const std::function<std::optional<MapNode>(v3s16)> &at) const;

private:
	struct Guard {
		std::string world;
		core::aabbox3d<s16> area;
		std::string breaking, placing;  // "" anyone, "-" nobody, else a permission
		std::string reason;
	};


	Server &m_server;
	sidecar::Outbox &m_outbox;
	std::map<s64, Guard> m_guards;  // by the id the runtime gave it
};

} // namespace modapi
