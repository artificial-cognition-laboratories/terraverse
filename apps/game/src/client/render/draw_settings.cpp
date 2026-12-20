// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/draw_settings.h"

#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/util/math/numeric.h"

namespace draw {

TextureSettings textures()
{
	const std::string leaves = g_settings->get("leaves_style");
	const std::string aligned = g_settings->get("world_aligned_mode");
	const std::string scale = g_settings->get("autoscale_mode");
	return {
		.leaves_style = leaves == "fancy" ? LEAVES_FANCY : leaves == "simple" ? LEAVES_SIMPLE : LEAVES_OPAQUE,
		.world_aligned_mode = aligned == "enable" ? WORLDALIGN_ENABLE
			: aligned == "force_solid" ? WORLDALIGN_FORCE
			: aligned == "force_nodebox" ? WORLDALIGN_FORCE_NODEBOX : WORLDALIGN_DISABLE,
		.autoscale_mode = scale == "enable" ? AUTOSCALE_ENABLE : scale == "force" ? AUTOSCALE_FORCE : AUTOSCALE_DISABLE,
		.node_texture_size = rangelim(g_settings->getU16("texture_min_size"), TEXTURE_FILTER_MIN_SIZE, 16384),
		.translucent_liquids = g_settings->getBool("translucent_liquids"),
		.connected_glass = g_settings->getBool("connected_glass"),
	};
}

LightSettings light()
{
	return {
		.alpha = g_settings->getFloat("lighting_alpha"),
		.beta = g_settings->getFloat("lighting_beta"),
		.boost = g_settings->getFloat("lighting_boost"),
		.boost_center = g_settings->getFloat("lighting_boost_center"),
		.boost_spread = g_settings->getFloat("lighting_boost_spread"),
	};
}

void lightCurve(float gamma)
{
	set_light_curve(gamma, light());
}

void lightCurve()
{
	lightCurve(g_settings->getFloat("display_gamma"));
}

} // namespace draw
