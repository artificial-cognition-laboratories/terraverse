// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/build/keep/focus.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/objects/entity_sao.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>
#include <limits>

namespace {

struct OnWay
{
	float off;   // nodes from the way
	float along; // nodes along it
};
// a point's distance from an eye's way, from where it is to LEAD on
OnWay onWay(const Focus::Eye &e, float lead, const v3f &p);
v3f middleOf(v3s16 block);

} // namespace

Focus::Focus(Opts o) : m_opts(o) {}

void Focus::see(std::vector<Eye> eyes)
{
	std::lock_guard<std::mutex> hold(m_lock);
	m_eyes = std::move(eyes);
}

Focus::View Focus::view() const
{
	std::lock_guard<std::mutex> hold(m_lock);
	return { m_eyes, m_opts };
}

float Focus::View::rank(v3s16 block) const
{
	if (eyes.empty())
		return 0;
	const v3f p = middleOf(block);
	float best = std::numeric_limits<float>::max();
	for (const Eye &e : eyes) {
		const OnWay w = onWay(e, opts.lead, p);
		best = std::min(best, w.off + w.along / 4);
	}
	return best;
}

bool Focus::View::beyond(v3s16 block) const
{
	if (eyes.empty())
		return false;
	const v3f p = middleOf(block);
	for (const Eye &e : eyes)
		if (onWay(e, opts.lead, p).off <= opts.reach)
			return false;
	return true;
}

std::vector<Focus::Eye> Focus::playersOf(ServerEnvironment &env)
{
	std::vector<Eye> out;
	for (RemotePlayer *player : env.getPlayers()) {
		PlayerSAO *sao = player->getPlayerSAO();
		if (!sao)
			continue;
		// (riding: the vehicle's velocity, as the server's sending reads it)
		ServerActiveObject *root = sao;
		while (root->getParent())
			root = root->getParent();
		EntitySAO *ridden = root == sao ? nullptr : dynamic_cast<EntitySAO *>(root);
		const v3f velocity = ridden ? ridden->getVelocity() : player->getSpeed();
		out.push_back({ sao->getBasePosition() / BS, velocity / BS });
	}
	return out;
}

namespace {

OnWay onWay(const Focus::Eye &e, float lead, const v3f &p)
{
	const v3f way = e.velocity * lead, to = p - e.at;
	const float l2 = way.getLengthSQ();
	const float t = l2 > 0 ? std::clamp(to.dotProduct(way) / l2, 0.0f, 1.0f) : 0.0f;
	return { (to - way * t).getLength(), std::sqrt(l2) * t };
}

v3f middleOf(v3s16 block)
{
	return v3f(block.X, block.Y, block.Z) * MAP_BLOCKSIZE + v3f(MAP_BLOCKSIZE / 2.0f);
}

} // namespace
