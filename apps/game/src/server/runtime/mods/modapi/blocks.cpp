#include "src/server/runtime/mods/modapi/blocks.h"
#include "src/server/runtime/clock/clock.h"

#include "library/universe/worlds/gen/terra/planet/planet.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/outbox.h"
#include "src/server/server.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/servermap.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include "src/server/runtime/mods/modapi/shape_wire.h"
#include "src/engine/platform/util/text/base64.h"
#include <cmath>

namespace modapi {

namespace {
// the most blocks one call reads or writes: 64³
constexpr s64 AREA_MOST = 64 * 64 * 64;
// what a world is called where the world isn't a planet (a flat check world)
const std::string FLAT = WorldClock::FLAT;
// "" anyone, "-" nobody, else a permission they must hold; never the world itself
bool allowed(Server &server, const std::string &rule, PlayerSAO *who);
// The shape at argument i: which sixteenths of the node its block fills, 256 rows along x (y major, then z), each
// two bytes little-endian, base64. None where it's absent or whole: the block fills its node.
std::optional<shape::Shape> shapeOf(const sidecar::Args &a, size_t i);
// the way its grain runs, "x", "y" or "z" (nil: as it comes, up), as the facedir a log lying that way has
u8 grainOf(const sidecar::Args &a, size_t i);
}

Blocks::Blocks(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox)
{}

sidecar::Entries Blocks::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	const auto node = [](const Args &a, size_t i) {
		return v3s16((s16)std::floor(a.number(i) + 0.5), (s16)std::floor(a.number(i + 1) + 0.5), (s16)std::floor(a.number(i + 2) + 0.5));
	};
	return {
		{ Call::WorldsList, [this](const Args &) {
			std::vector<std::string> ids = terraBodyIds(m_server.world());
			return answers::strings(ids.empty() ? std::vector<std::string>{ FLAT } : std::move(ids));
		} },
		// [world, x, y, z] → its name ("air" too), or nil where the land isn't made
		{ Call::WorldGet, [this, node](const Args &a) -> sidecar::Answer {
			const v3s16 p = on(a.string(0), node(a, 1));
			if (!made({ p, p }))
				return answers::none();
			const MapNode n = m_server.getEnv().getMap().getNode(p);
			return answers::string(m_server.getNodeDefManager()->get(n).name);
		} },
		{ Call::WorldSet, [this, node](const Args &a) {
			const v3s16 p = on(a.string(0), node(a, 1));
			const u16 content = contentOf(a.string(4));
			if (!made({ p, p }))
				throw Refusal("NOT_MADE", "nobody has been there: the land isn't made yet (world.load it first)");
			const std::optional<shape::Shape> shape = shapeOf(a, 5);
			m_server.getEnv().setNode(p, MapNode(content, 0, grainOf(a, 6)));
			if (shape) // (after: setting a node drops its shape)
				m_server.getEnv().getMap().setShape(p, *shape);
			return answers::none();
		} },
		// [world, box, block, shape?]: every place in it, each cut to the shape if there's one
		{ Call::WorldFill, [this](const Args &a) {
			const auto box = area(a.string(0), a, 1);
			const MapNode node(contentOf(a.string(7)), 0, grainOf(a, 9));
			const std::optional<shape::Shape> shape = shapeOf(a, 8);
			write(box, [&](v3s16) { return node; });
			if (shape) {
				Map &map = m_server.getEnv().getMap();
				for (s16 z = box.MinEdge.Z; z <= box.MaxEdge.Z; z++)
					for (s16 y = box.MinEdge.Y; y <= box.MaxEdge.Y; y++)
						for (s16 x = box.MinEdge.X; x <= box.MaxEdge.X; x++)
							map.setShape({ x, y, z }, *shape);
			}
			return answers::none();
		} },
		// [world, box, from, to]: what's `from` in it becomes `to`
		{ Call::WorldReplace, [this](const Args &a) {
			const auto box = area(a.string(0), a, 1);
			const u16 from = contentOf(a.string(7));
			const MapNode to(contentOf(a.string(8)));
			Map &map = m_server.getEnv().getMap();
			write(box, [&](v3s16 p) { return map.getNode(p).getContent() == from ? std::optional(to) : std::nullopt; });
			return answers::none();
		} },
		// [world, box, block] → [x, y, z, x, y, z, …]: every place holding it
		{ Call::WorldFind, [this](const Args &a) -> sidecar::Answer {
			const auto box = area(a.string(0), a, 1);
			const u16 content = contentOf(a.string(7));
			if (!made(box))
				throw Refusal("NOT_MADE", "some of that area isn't made yet (world.load it first)");
			std::vector<v3s16> found;
			Map &map = m_server.getEnv().getMap();
			for (s16 z = box.MinEdge.Z; z <= box.MaxEdge.Z; z++)
				for (s16 y = box.MinEdge.Y; y <= box.MaxEdge.Y; y++)
					for (s16 x = box.MinEdge.X; x <= box.MaxEdge.X; x++)
						if (map.getNode({ x, y, z }).getContent() == content)
							found.push_back({ x, y, z });
			return [found = std::move(found)](sidecar::mp::Writer &w) {
				w.array((u32)found.size() * 3);
				for (const v3s16 &p : found) {
					w.integer(p.X);
					w.integer(p.Y);
					w.integer(p.Z);
				}
			};
		} },
		// [world, box]: make the land there (on the emerge threads); world.made says when it is
		{ Call::WorldEmerge, [this](const Args &a) {
			const auto box = area(a.string(0), a, 1);
			const v3s16 lo = getNodeBlockPos(box.MinEdge), hi = getNodeBlockPos(box.MaxEdge);
			ServerMap &map = m_server.getEnv().getServerMap();
			for (s16 z = lo.Z; z <= hi.Z; z++)
				for (s16 y = lo.Y; y <= hi.Y; y++)
					for (s16 x = lo.X; x <= hi.X; x++)
						map.getBlockOrEmerge({ x, y, z }, true);
			return answers::none();
		} },
		{ Call::WorldMade, [this](const Args &a) {
			return answers::boolean(made(area(a.string(0), a, 1)));
		} },
		// [id, world, box, break, place, reason]
		{ Call::WorldGuard, [this](const Args &a) {
			const std::string world = a.string(1);
			m_guards.insert_or_assign(a.integer(0), Guard{ world, area(world, a, 2), a.string(8), a.string(9), a.string(10) });
			return answers::none();
		} },
		{ Call::WorldUnguard, [this](const Args &a) {
			m_guards.erase(a.integer(0));
			return answers::none();
		} },
	};
}

std::optional<std::string> Blocks::refuses(Action action, PlayerSAO *who, v3s16 p) const
{
	for (const auto &[id, g] : m_guards) {
		if (!g.area.isPointInside(p) || g.world != worldOf(p))
			continue;
		if (!allowed(m_server, action == Action::Break ? g.breaking : g.placing, who))
			return g.reason;
	}
	return std::nullopt;
}

void Blocks::placed(v3s16 p, const std::string &block, const std::string &player)
{
	m_outbox.post(sidecar::Event::Placed, 6, [&](sidecar::mp::Writer &w) {
		w.string(worldOf(p));
		w.integer(p.X);
		w.integer(p.Y);
		w.integer(p.Z);
		w.string(block);
		w.string(player);
	});
}

void Blocks::broken(v3s16 p, const std::string &block, const std::string &player)
{
	m_outbox.post(sidecar::Event::Broken, 6, [&](sidecar::mp::Writer &w) {
		w.string(worldOf(p));
		w.integer(p.X);
		w.integer(p.Y);
		w.integer(p.Z);
		w.string(block);
		w.string(player);
	});
}

std::string Blocks::worldOf(v3s16 p) const
{
	const planet::Atlas *atlas = m_server.atlas();
	if (!atlas)
		return FLAT;
	const int body = atlas->bodyAt(planet::Atlas::moverNode(p.X, p.Y, p.Z)).value_or(planet::Atlas::HOME);
	return m_server.bodyWorlds().at(body).id;
}

v3s16 Blocks::on(const std::string &world, v3s16 p) const
{
	if (const std::string there = worldOf(p); there != world)
		throw sidecar::Refusal("WRONG_WORLD", "(" + std::to_string(p.X) + ", " + std::to_string(p.Y) + ", " +
				std::to_string(p.Z) + ") is on " + there + ", not " + world);
	return p;
}

core::aabbox3d<s16> Blocks::area(const std::string &world, const sidecar::Args &a, size_t i) const
{
	const auto at = [&](size_t k) { return (s16)std::floor(a.number(i + k) + 0.5); };
	return area(world, { at(0), at(1), at(2) }, { at(3), at(4), at(5) });
}

core::aabbox3d<s16> Blocks::area(const std::string &world, v3s16 a, v3s16 b) const
{
	core::aabbox3d<s16> box(a);
	box.addInternalPoint(b);
	const v3s16 size = box.MaxEdge - box.MinEdge + v3s16(1, 1, 1);
	if ((s64)size.X * size.Y * size.Z > AREA_MOST)
		throw sidecar::Refusal("AREA_TOO_LARGE", "an area is at most 64³ blocks at once");
	on(world, box.MinEdge);
	on(world, box.MaxEdge);
	return box;
}

u16 Blocks::contentOf(const std::string &name) const
{
	content_t id;
	if (!m_server.getNodeDefManager()->getId(name, id))
		throw sidecar::Refusal("BLOCK_UNDECLARED", "there's no block " + name);
	return id;
}

bool Blocks::made(const core::aabbox3d<s16> &area) const
{
	const v3s16 lo = getNodeBlockPos(area.MinEdge), hi = getNodeBlockPos(area.MaxEdge);
	ServerMap &map = m_server.getEnv().getServerMap();
	for (s16 z = lo.Z; z <= hi.Z; z++)
		for (s16 y = lo.Y; y <= hi.Y; y++)
			for (s16 x = lo.X; x <= hi.X; x++) {
				// loaded, or saved: loading it from disk is a read, not making land
				MapBlock *b = map.emergeBlock({ x, y, z }, false);
				if (!b || !b->isGenerated())
					return false;
			}
	return true;
}

void Blocks::write(const core::aabbox3d<s16> &area, const std::function<std::optional<MapNode>(v3s16)> &at) const
{
	if (!made(area))
		throw sidecar::Refusal("NOT_MADE", "some of that area isn't made yet (world.load it first)");
	Map &map = m_server.getEnv().getMap();
	std::map<v3s16, MapBlock *> modified;
	map.setNodes(area.MinEdge, area.MaxEdge, at, modified);
	MapEditEvent event;
	event.type = MEET_OTHER;
	event.setModifiedBlocks(modified);
	map.dispatchEvent(event);
}

namespace {

bool allowed(Server &server, const std::string &rule, PlayerSAO *who)
{
	// a guard is on players: the world itself (a blast, something falling) goes where it goes
	if (!who || rule.empty())
		return true;
	if (rule == "-")
		return false;
	return server.checkPriv(who->getPlayer()->getName(), rule);
}

std::optional<shape::Shape> shapeOf(const sidecar::Args &a, size_t i)
{
	if (a.size() <= i || a.nil(i))
		return std::nullopt;
	return shape_wire::decode(base64_decode(a.string(i)));
}

u8 grainOf(const sidecar::Args &a, size_t i)
{
	if (a.size() <= i || a.nil(i))
		return 0;
	// facedir's top toward +x (3 << 2), +z (1 << 2), or up: what peel::facedir gives a log cut along that axis
	const std::string axis = a.string(i);
	if (axis == "x")
		return 3 << 2;
	if (axis == "z")
		return 1 << 2;
	if (axis == "y")
		return 0;
	throw sidecar::Refusal("ARGUMENT_INVALID", "a block's axis is x, y or z, not " + axis);
}

} // namespace

} // namespace modapi
