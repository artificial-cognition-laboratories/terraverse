// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/effects/effects.h"
#include <algorithm>

namespace effects {

Effects::Effects(Opts opts) :
	m_pool({ .most = opts.most })
{}

void Effects::clear()
{
	m_pool.clear(m_playing.owners());
	m_playing.clear();
}

void Effects::step(float dt, const Solid &solid)
{
	m_playing.emit(dt, m_pool);
	m_pool.step(dt, m_playing.owners(), solid);
	m_playing.sweep();
	light();
}

void Effects::light()
{
	m_lights.clear();
	for (const Owner &o : m_playing.owners()) {
		if (!o.used || o.def->def.light.radius <= 0)
			continue;
		const LightDef &l = o.def->def.light;
		const float life = std::max(o.def->def.life, 1e-3f);
		float bright = at(o.def->light, o.age / life);
		if (!o.emitting)
			bright *= l.fade > 0 ? std::max(0.f, 1 - o.stopped / l.fade) : 0.f;
		if (bright <= 0.01f)
			continue;
		// (a bolt's is midway along it)
		v3f place = o.at;
		if (!o.path.empty()) {
			v3f sum(0, 0, 0);
			for (const Owner::Segment &s : o.path)
				sum += (s.a + s.b) * 0.5f;
			place += sum / (float)o.path.size();
		}
		m_lights.push_back({ place, l.rgb * bright, l.radius });
	}
	std::sort(m_lights.begin(), m_lights.end(), [](const Light &a, const Light &b) {
		return a.rgb.X + a.rgb.Y + a.rgb.Z > b.rgb.X + b.rgb.Y + b.rgb.Z;
	});
}

Effects::Stats Effects::stats() const
{
	return { .voxels = m_pool.size(), .playing = m_playing.emitting(), .dropped = m_pool.dropped() };
}

} // namespace effects
