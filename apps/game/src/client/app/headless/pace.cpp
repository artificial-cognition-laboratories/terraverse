// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/pace.h"
#include "src/client/world/session/client.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/render/map/clientmap.h"
#include "src/shared/platform/system/log.h"
#include "src/shared/map/block/mapblock.h"
#include "src/shared/base/constants.h"
#include <algorithm>

namespace headless {

namespace {

constexpr double BUDGET = 1000.0 / 60; // ms: a frame at 60 a second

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

void Pace::say(unsigned long long now)
{
	const auto share = [this](const int (&k)[3]) {
		return std::to_string(k[0]) + "/" + std::to_string(k[1]) + "/" + std::to_string(k[2]);
	};
	actionstream << "PACE t " << now / 1000.0 << " speed " << m_velocity.getLength()
			<< " steps " << m_steps << " mean " << m_total / std::max(1, m_steps) << " worst " << m_worst
			<< " over " << m_over << " here " << share(m_here) << " ahead " << share(m_ahead)
			<< " (missing/come/meshed)" << std::endl;
	m_since = now;
	m_steps = m_over = 0;
	m_total = m_worst = 0;
	std::fill(std::begin(m_here), std::end(m_here), 0);
	std::fill(std::begin(m_ahead), std::end(m_ahead), 0);
}

} // namespace headless
