// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/pace.h"
#include "src/client/world/session/client.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/render/map/clientmap.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/platform/base/constants.h"
#include <algorithm>

namespace headless {

namespace {

constexpr double BUDGET = 1000.0 / 60; // ms: a frame at 60 a second
// what's looked at round it, blocks: across (the near world's meshes at the default range), down and up
constexpr s16 AROUND = 10, BELOW = 8, ABOVE = 3;
constexpr unsigned long long FORGOTTEN_AFTER = 10000; // ms: a block this long come and still not meshed is forgotten

} // namespace

Pace::Pace(Opts opts) : o(opts) {}

void Pace::step(double ms, unsigned long long now)
{
	LocalPlayer *player = o.client.getEnv().getLocalPlayer();
	if (!player)
		return;
	const v3f at = player->getPosition() / BS;
	if (m_was)
		m_velocity = (at - *m_was) * 60.f; // (a step's a sixtieth: the body's STEP)
	m_was = at;
	m_steps++;
	m_total += ms;
	m_worst = std::max(m_worst, ms);
	m_over += ms > BUDGET;
	m_here[(int)known(getNodeBlockPos(floatToInt(at, 1)))]++;
	m_ahead[(int)known(getNodeBlockPos(floatToInt(at + m_velocity, 1)))]++;
	if (m_since == 0)
		m_since = now;
	if (now - m_since >= 1000)
		say(now);
}

Pace::Known Pace::known(v3s16 block) const
{
	const MapBlock *b = o.client.getEnv().getClientMap().getBlockNoCreateNoEx(block);
	if (!b)
		return Known::Missing;
	return b->meshes_made > 0 ? Known::Meshed : Known::Come; // (an empty one keeps no mesh)
}

Pace::Forgotten Pace::forgotten(v3s16 here, unsigned long long now)
{
	Forgotten out;
	ClientMap &map = o.client.getEnv().getClientMap();
	std::unordered_map<v3s16, unsigned long long> come;
	for (s16 z = -AROUND; z <= AROUND; z++)
		for (s16 x = -AROUND; x <= AROUND; x++)
			for (s16 y = -BELOW; y <= ABOVE; y++) {
				const v3s16 p = here + v3s16(x, y, z);
				const MapBlock *b = map.getBlockNoCreateNoEx(p);
				if (!b)
					continue;
				const auto was = m_come.find(p);
				const unsigned long long since = was == m_come.end() ? now : was->second;
				come[p] = since;
				out.held++;
				out.meshed += b->meshes_made > 0;
				if (b->meshes_made == 0 && now - since >= FORGOTTEN_AFTER) {
					out.count++;
					if (out.some.size() < 3)
						out.some.push_back(p);
				}
			}
	m_come = std::move(come); // (one gone from round it and back counts again from then)
	return out;
}

void Pace::say(unsigned long long now)
{
	const auto share = [this](const int (&k)[3]) {
		return std::to_string(k[0]) + "/" + std::to_string(k[1]) + "/" + std::to_string(k[2]);
	};
	actionstream << "PACE t " << now / 1000.0 << " speed " << m_velocity.getLength()
			<< " steps " << m_steps << " mean " << m_total / std::max(1, m_steps) << " worst " << m_worst
			<< " over " << m_over << " here " << share(m_here) << " ahead " << share(m_ahead)
			<< " (missing/come/meshed)";
	if (const LocalPlayer *player = o.client.getEnv().getLocalPlayer()) {
		const Forgotten f = forgotten(getNodeBlockPos(floatToInt(player->getPosition() / BS, 1)), now);
		actionstream << " round " << f.held << " held " << f.meshed << " meshed, forgotten " << f.count;
		for (const v3s16 &p : f.some)
			actionstream << " " << p;
	}
	actionstream << std::endl;
	m_since = now;
	m_steps = m_over = 0;
	m_total = m_worst = 0;
	std::fill(std::begin(m_here), std::end(m_here), 0);
	std::fill(std::begin(m_ahead), std::end(m_ahead), 0);
}

} // namespace headless
