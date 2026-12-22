#include "src/server/runtime/mods/modapi/structures.h"

#include "src/server/server.h"
#include "src/server/runtime/mods/modapi/blocks.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/util/text/base64.h"
#include <json/json.h>
#include <map>
#include <sstream>

namespace modapi {

namespace {
// A cell: its block's place in the palette (two bytes, little end first), then its param2.
constexpr size_t CELL = 3;
}

Structures::Structures(Opts o) :
	m_server(o.server),
	m_blocks(o.blocks)
{}

sidecar::Entries Structures::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [world, box] → JSON { size: [x, y, z], palette: [names], cells: base64 }, x fastest, then y, then z
		{ Call::WorldCopy, [this](const Args &a) {
			const auto box = m_blocks.area(a.string(0), a, 1);
			if (!m_blocks.made(box))
				throw Refusal("NOT_MADE", "some of that area isn't made yet (world.load it first)");
			const NodeDefManager *ndef = m_server.getNodeDefManager();
			Map &map = m_server.getEnv().getMap();
			std::map<content_t, u16> index;
			Json::Value palette(Json::arrayValue);
			std::string cells;
			for (s16 z = box.MinEdge.Z; z <= box.MaxEdge.Z; z++)
				for (s16 y = box.MinEdge.Y; y <= box.MaxEdge.Y; y++)
					for (s16 x = box.MinEdge.X; x <= box.MaxEdge.X; x++) {
						const MapNode n = map.getNode({ x, y, z });
						auto [it, added] = index.try_emplace(n.getContent(), (u16)index.size());
						if (added)
							palette.append(ndef->get(n).name);
						cells += char(it->second & 0xff);
						cells += char(it->second >> 8);
						cells += char(n.getParam2());
					}
			Json::Value out;
			const v3s16 size = box.MaxEdge - box.MinEdge + v3s16(1, 1, 1);
			out["size"].append(size.X);
			out["size"].append(size.Y);
			out["size"].append(size.Z);
			out["palette"] = palette;
			out["cells"] = base64_encode(cells);
			Json::StreamWriterBuilder b;
			b["indentation"] = "";
			return answers::string(Json::writeString(b, out));
		} },
		// [world, x, y, z, structure JSON, keep air]: its least corner at x, y, z; keeping air, the air in it
		// leaves what's there
		{ Call::WorldPaste, [this](const Args &a) {
			Json::CharReaderBuilder b;
			Json::Value s;
			std::string errors;
			std::istringstream in(a.string(4));
			if (!Json::parseFromStream(b, in, &s, &errors) || !s["size"].isArray() || s["size"].size() != 3 ||
					!s["palette"].isArray() || !s["cells"].isString())
				throw Refusal("ARGUMENT_INVALID", "a structure is what world.copy gave");
			const v3s16 size(s["size"][0].asInt(), s["size"][1].asInt(), s["size"][2].asInt());
			const v3s16 lo = floatToInt(a.vec(1), 1);
			// (the same checks as an area: on this world, not too large)
			const auto area = m_blocks.area(a.string(0), lo, lo + size - v3s16(1, 1, 1));
			const std::string cells = base64_decode(s["cells"].asString());
			if (size.X <= 0 || size.Y <= 0 || size.Z <= 0 || cells.size() != CELL * size.X * size.Y * size.Z)
				throw Refusal("ARGUMENT_INVALID", "a structure's cells don't fill its size");
			std::vector<content_t> contents;
			for (const Json::Value &name : s["palette"])
				contents.push_back(m_blocks.contentOf(name.asString()));
			// every cell checked before any is written: a structure is put down whole or not at all
			const auto entry = [&](size_t i) { return u16(u8(cells[i]) | u16(u8(cells[i + 1])) << 8); };
			for (size_t i = 0; i < cells.size(); i += CELL)
				if (entry(i) >= contents.size())
					throw Refusal("ARGUMENT_INVALID", "a structure's cell names no block in its palette");
			const bool keepAir = a.boolean(5);
			m_blocks.write(area, [&](v3s16 p) -> std::optional<MapNode> {
				const v3s16 r = p - lo;
				const size_t i = CELL * ((size_t(r.Z) * size.Y + r.Y) * size.X + r.X);
				const content_t c = contents[entry(i)];
				if (keepAir && c == CONTENT_AIR)
					return std::nullopt;
				return MapNode(c, 0, u8(cells[i + 2]));
			});
			return answers::none();
		} },
	};
}

} // namespace modapi
