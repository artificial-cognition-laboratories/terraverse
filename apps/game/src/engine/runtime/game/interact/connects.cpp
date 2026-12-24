// Terraverse: connecting blocks (sprint 201). See connects.h.
#include "src/engine/runtime/game/interact/connects.h"

#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/gamedef.h"

namespace interact::connects {

namespace {
// The ways round a block, a bit each, as 4dir faces: +z, +x, −z, −x.
constexpr v3s16 WAYS[4] = { v3s16(0, 0, 1), v3s16(1, 0, 0), v3s16(0, 0, -1), v3s16(-1, 0, 0) };
// The block at p drawn the way that joins what's round it, if it's one that connects.
void redraw(ServerEnvironment &env, const NodeDefManager &ndef, v3s16 p);
} // namespace

void around(ServerEnvironment &env, v3s16 p)
{
	const NodeDefManager &ndef = *env.getGameDef()->ndef();
	redraw(env, ndef, p);
	for (const v3s16 way : WAYS)
		redraw(env, ndef, p + way);
}

namespace {

void redraw(ServerEnvironment &env, const NodeDefManager &ndef, v3s16 p)
{
	Map &map = env.getMap();
	bool loaded;
	MapNode n = map.getNode(p, &loaded);
	const ContentFeatures &f = ndef.get(n);
	if (!loaded || f.ways.empty())
		return;
	u8 mask = 0;
	for (u8 i = 0; i < 4; i++) {
		const ContentFeatures &o = ndef.get(map.getNode(p + WAYS[i]));
		if (o.connects == f.connects || (o.drawtype == NDT_NORMAL && o.walkable))
			mask |= (u8)(1 << i);
	}
	const content_t way = ndef.getId(f.ways[mask]);
	// (drawn in the world's frame: never turned by the facing it was placed with)
	if (way == n.getContent() && (n.param2 & 0x03) == 0)
		return;
	n.setContent(way);
	n.param2 &= ~0x03;
	env.swapNode(p, n);
}

} // namespace

} // namespace interact::connects
