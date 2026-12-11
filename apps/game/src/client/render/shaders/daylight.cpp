// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/shaders/daylight.h"
#include "src/shared/util/text/string.h"

namespace {

class Setter : public IShaderUniformSetter
{
public:
	Setter(const Daylight &daylight, const video::SColorf &ground) : m_daylight(daylight), m_ground_albedo(ground) {}

	void onSetUniforms(video::IMaterialRendererServices *services) override
	{
		// (one uniform for both stages: the far view lights its vertices, the rest their pixels)
		m_way.set(m_daylight.way, services);
		m_sun.set(m_daylight.sun, services);
		m_sky.set(m_daylight.sky, services);
		m_ground.set(m_ground_albedo, services);
	}

private:
	const Daylight &m_daylight;
	const video::SColorf &m_ground_albedo;
	CachedPixelShaderSetting<float, 3> m_way{ "sunWay" };
	CachedPixelShaderSetting<float, 3> m_sun{ "sunLight" };
	CachedPixelShaderSetting<float, 3> m_sky{ "skyLight" };
	CachedPixelShaderSetting<float, 3> m_ground{ "groundAlbedo" };
};

} // namespace

IShaderUniformSetter *DaylightUniforms::create(const std::string &name)
{
	if (str_starts_with(name, "shadow/"))
		return nullptr; // (the shadow map's own shaders take no light)
	return new Setter(m_daylight, m_ground);
}
