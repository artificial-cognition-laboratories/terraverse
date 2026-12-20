// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/render/shaders/shader.h"
#include <memory>

namespace far {

// What the shader needs while the far view draws (scene units unless said).
struct DrawState
{
	float cut = 0;
	float share = 0;    // 0 down in the air's haze .. 1 above the air, seeing the planet
	float sea = 0;      // the scene y of the sea
	float place[4] = {}; // the eye: map x, z (blocks), altitude (m), unused
	float air = 1;      // m: the air's scale height
	float behind = 0;   // 1: a stand-in, behind everything
	float under = 0;    // 1: the pass under the near world, for its cracks: land only, never a plant (unmasked, a far
	                    // crown over the eye showed against the sky wherever the near world left it)
	float level = -1;   // with far_view_debug_levels: the tile being drawn's level, to tint it by (−1: none)
	// the near world's columns in the tile's region (far/mask.h): 0 none
	float mask = 0;
	float mask_shift[2] = {}; // the tile's grid position to the mask's, cells (+½: a cell's edge)
	float mask_size[2] = { 1, 1 }; // texels
	float mask_base = 0;     // the block the mask's heights are from
	float layer = 0;         // a height over the sea (blocks) to the map's y, just under a face on it
	float range = 0;         // scene units: past this from the eye nothing's drawn, whatever the tile's level
	float show_mask = 0;     // far_view_debug_mask: what the mask drops painted magenta, not dropped
	// the land as boxes (tiles/boxes.h): 1 while a tile's boxes are drawn
	float boxes = 0;
	float cell = 1;          // its cells' size (blocks)
	float water = 0;         // the sea's datum (the horizon's water level + 1)
	// a stand-in's hole: the part of it drawn, cells from its corner (x0, z0, x1, z1); x0 −1: all of it
	float hole[4] = { -1, -1, -1, -1 };
	float smooth = 0;        // 1: a smooth tile (Boxes::smooth), not its faces
	float first = 0;         // the tile's face its draw starts at (Boxes::Run): its slots' first
	// each cell a touch lighter or darker, as the near ground's voxels (ground_voxel_tint), fading as one nears a
	// pixel: tint its share (0..0.1), scale the pixels a block covers a block off (detail::Sight), and the tile's first
	// cell's place on its level's grid (wrapped: a float's exact), its level, its region, so the noise runs on across
	// its neighbours
	float tint = 0;
	float scale = 1;
	float origin[4] = {};
	// the tile's first block on its level's grid (x, z), wrapped at a multiple of the tree spots' lattice (and past
	// any planet's grid), so the crowns painted on it fall where its neighbours' do (far_globe_shader: crowns)
	float blocks[2] = {};
};

// Tells far_globe_shader the DrawState, at each draw.
class Uniforms : public IShaderUniformSetterRC
{
public:
	explicit Uniforms(std::shared_ptr<const DrawState> state) : m_state(std::move(state)) {}
	void onSetUniforms(video::IMaterialRendererServices *services) override;

private:
	std::shared_ptr<const DrawState> m_state;
	CachedPixelShaderSetting<float> m_cut_pixel{"farCut"};
	CachedPixelShaderSetting<float> m_share{"farShare"};
	CachedVertexShaderSetting<float> m_sea{"farSea"};
	CachedVertexShaderSetting<float, 4> m_place_vertex{"farPlace"};
	CachedPixelShaderSetting<float, 4> m_place_pixel{"farPlace"};
	CachedPixelShaderSetting<float> m_air{"farAir"};
	CachedPixelShaderSetting<float> m_behind{"farBehind"};
	CachedPixelShaderSetting<float> m_under{"farUnder"};
	CachedPixelShaderSetting<float> m_level{"farLevel"};
	CachedPixelShaderSetting<float> m_mask{"farMask"};
	CachedPixelShaderSetting<float, 2> m_mask_shift{"farMaskShift"};
	CachedPixelShaderSetting<float, 2> m_mask_size{"farMaskSize"};
	CachedPixelShaderSetting<float> m_mask_base{"farMaskBase"};
	CachedPixelShaderSetting<float> m_layer{"farLayer"};
	CachedPixelShaderSetting<float> m_range{"farRange"};
	CachedPixelShaderSetting<float> m_show_mask{"farShowMask"};
	CachedVertexShaderSetting<float> m_boxes{"farBoxes"};
	CachedVertexShaderSetting<float> m_cell{"farCell"};
	CachedVertexShaderSetting<float> m_water{"farWater"};
	CachedVertexShaderSetting<float, 4> m_hole{"farHole"};
	CachedVertexShaderSetting<float> m_first{"farFirst"};
	CachedVertexShaderSetting<float> m_smooth{"farSmooth"};
	CachedVertexShaderSetting<float> m_tint{"farTint"};
	CachedVertexShaderSetting<float> m_scale{"farScale"};
	CachedVertexShaderSetting<float, 4> m_origin{"farOrigin"};
	CachedPixelShaderSetting<float, 2> m_blocks{"farBlocks"};
};

} // namespace far
