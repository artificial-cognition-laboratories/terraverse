// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// What a body's told in words: the blocks round it, named, and what's said in the chat.
#include "src/client/app/headless/senses/sense.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/util/text/string.h"
#include "src/engine/runtime/state/map/map.h"

namespace headless::senses {

namespace {

class Blocks : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		const v3s16 here = floatToInt(now.player.getPosition(), BS);
		const NodeDefManager *ndef = now.client.getNodeDefManager();
		Map &map = now.client.getEnv().getMap();
		Json::Value seen;
		const v3f at = place::said(intToFloat(here, BS) / BS);
		seen["at"] = place::list({ at.X, at.Y, at.Z });
		seen["blocks"] = Json::Value(Json::arrayValue);
		constexpr int R = BLOCKS_REACH;
		for (s16 dx = -R; dx <= R; dx++)
			for (s16 dy = -R; dy <= R; dy++)
				for (s16 dz = -R; dz <= R; dz++) {
					bool valid = false;
					const MapNode n = map.getNodeSeen(here, here + v3s16(dx, dy, dz), &valid);
					if (!valid || n.getContent() == CONTENT_AIR || n.getContent() == CONTENT_IGNORE)
						continue;
					Json::Value b(Json::arrayValue);
					// in the world place's axes: east, north, up
					b.append(dx);
					b.append(dz);
					b.append(dy);
					b.append(ndef->get(n).name);
					seen["blocks"].append(b);
				}
		Json::Value r;
		r["text"] = seen;
		return { r };
	}
};

class Chat : public Sense
{
public:
	std::vector<Json::Value> read(const Moment &now) override
	{
		std::vector<Json::Value> out;
		while (std::optional<ChatMessage> said = now.client.takeChatMessage()) {
			Json::Value r;
			r["text"]["from"] = wide_to_utf8(said->sender);
			r["text"]["text"] = wide_to_utf8(said->message);
			out.push_back(r);
		}
		return out;
	}
};

} // namespace

std::unique_ptr<Sense> blocks() { return std::make_unique<Blocks>(); }
std::unique_ptr<Sense> chat() { return std::make_unique<Chat>(); }

} // namespace headless::senses
