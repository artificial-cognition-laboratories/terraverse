// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <SMaterial.h>

namespace shadows {

constexpr unsigned SUN_LAYER = 3;    // the sun's shadow map (shadow_map.glsl: ShadowMapSampler)
constexpr unsigned CANOPY_LAYER = 5; // the canopy's heights from above (canopy.glsl: canopyMap, sprint 162)

// What the shadows' pass makes for the frame's shaders to read (ShadowRenderer::maps); none of either: not drawn
struct Maps
{
	video::ITexture *sun = nullptr;
	video::ITexture *canopy = nullptr;
};

// The maps put on a material's layers for it, as every shader that receives shadows samples them; none: taken off
// (a pass drawing one never reads it). Sprint 160: the map's blocks and the marched ground each did it in their own
// words, and the plants not at all, so a plant's shader read an empty layer as full shade.
inline void layer(video::SMaterial &material, const Maps &maps)
{
	const auto put = [&](unsigned at, video::ITexture *map, video::E_TEXTURE_MIN_FILTER min, video::E_TEXTURE_MAG_FILTER mag) {
		video::SMaterialLayer &layer = material.TextureLayers[at];
		layer.Texture = map;
		if (!map)
			return;
		layer.TextureWrapU = video::ETC_CLAMP_TO_EDGE;
		layer.TextureWrapV = video::ETC_CLAMP_TO_EDGE;
		layer.MinFilter = min;
		layer.MagFilter = mag;
		layer.AnisotropicFilter = 0;
	};
	// (the sun's unfiltered: the shader filters it; the card's would smear coloured shadows)
	put(SUN_LAYER, maps.sun, video::ETMINF_NEAREST_MIPMAP_NEAREST, video::ETMAGF_NEAREST);
	// (the canopy's heights blended between texels: a crown's edge soft, as the sky round it is)
	put(CANOPY_LAYER, maps.canopy, video::ETMINF_LINEAR_MIPMAP_NEAREST, video::ETMAGF_LINEAR);
}

} // namespace shadows
