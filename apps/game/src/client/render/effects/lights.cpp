// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/effects/lights.h"

#include "src/engine/platform/util/text/string.h"
#include <algorithm>

namespace {

class Setter : public IShaderUniformSetter
{
public:
	explicit Setter(const EffectLightUniforms::Frame &frame) : m_frame(frame) {}

	void onSetUniforms(video::IMaterialRendererServices *services) override
	{
		m_place.set(m_frame.place.data(), services);
		m_colour.set(m_frame.colour.data(), services);
	}

private:
	const EffectLightUniforms::Frame &m_frame;
	CachedPixelShaderSetting<float, EffectLightUniforms::MOST * 4> m_place{ "effectLightPlace" };
	CachedPixelShaderSetting<float, EffectLightUniforms::MOST * 3> m_colour{ "effectLightColour" };
};

} // namespace

void EffectLightUniforms::set(const std::vector<effects::Effects::Light> &lights, v3f origin, float scale, v3f eye)
{
	// the most that matter to the eye: brightness over distance, past what each reaches
	std::vector<const effects::Effects::Light *> near;
	for (const auto &l : lights)
		near.push_back(&l);
	const auto worth = [eye](const effects::Effects::Light *l) {
		const float d = std::max((l->at - eye).getLength() - l->radius, 1.f);
		return (l->rgb.X + l->rgb.Y + l->rgb.Z) / d;
	};
	const size_t n = std::min(near.size(), MOST);
	std::partial_sort(near.begin(), near.begin() + n, near.end(), [&](auto *a, auto *b) { return worth(a) > worth(b); });
	m_frame = {};
	for (size_t i = 0; i < n; i++) {
		const v3f at = (near[i]->at - origin) * scale;
		m_frame.place[i * 4] = at.X;
		m_frame.place[i * 4 + 1] = at.Y;
		m_frame.place[i * 4 + 2] = at.Z;
		m_frame.place[i * 4 + 3] = near[i]->radius * scale;
		m_frame.colour[i * 3] = near[i]->rgb.X;
		m_frame.colour[i * 3 + 1] = near[i]->rgb.Y;
		m_frame.colour[i * 3 + 2] = near[i]->rgb.Z;
	}
}

IShaderUniformSetter *EffectLightUniforms::create(const std::string &name)
{
	if (str_starts_with(name, "shadow/"))
		return nullptr;
	return new Setter(m_frame);
}
