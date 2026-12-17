// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/far/land/terrain.h"
#include "src/client/views/game/far/grain.h"
#include "src/client/views/game/far/tiles/mask.h"
#include "irr_ptr.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <CMeshBuffer.h>
#include <ISceneNode.h>
#include <SMaterial.h>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace frame { class Budget; }
class AtlasView;
class Camera;
class ClientMap;
class IShaderSource;
class ITextureSource;
class NodeDefManager;
namespace video { class ITexture; }
namespace planet { class Atlas; }

namespace far {

class Mask;
class Palette;
class Tiles;
struct DrawState;
struct Drawn;
class Uniforms;

/*
	The far view: the planet beyond the loaded map blocks, out to the
	horizon, seen from the player's camera. Its tiles are far::Tiles' for
	the player's eye, placed where the near world's blocks are drawn
	(AtlasView), so the two are one surface; up through the air the haze
	gives way to the whole planet.

	It draws everywhere but the map block columns the near world draws
	(far/coverage.h, far/mask.h), so the two meet at the blocks' own square
	edge and never overlap: a column not loaded yet shows the far land.

	Drawn right after the sky with the camera's depth projection. Its depth
	remains for near blocks and clouds, so a cloud behind distant terrain is
	occluded.
*/
class View : public scene::ISceneNode
{
public:
	View(scene::ISceneManager *smgr, IShaderSource *ssrc, ITextureSource *tsrc,
			const NodeDefManager *ndef, const Horizon &horizon, const planet::Atlas &atlas, int body,
			frame::Budget &shared); // `shared`: the frame's time for what can wait, its tiles' installs drawn from it
	~View();

	// Once a frame, before drawing. `near_range`: how far the map blocks are
	// drawn, in blocks. `fog_limit`: a server's fog distance, in blocks.
	// Where the near world's plants are drawn, each frame (plants::Draw::planted): the far view's give way only there
	void planted(Mask::Planted planted) { m_planted = planted; }
	void update(const Camera &camera, ClientMap &map, float near_range, bool range_all,
			std::optional<float> fog_limit, v3f velocity);

	// Whether it draws this frame, and how far off what it draws can be
	// (scene units): the fog follows it.
	bool showing() const { return m_showing; }
	float reach() const { return m_reach; }
	const Palette &palette() const { return *m_palette; }

	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

	// Rereads the far view's settings (they're watched).
	void readSettings();

private:
	// A tile's land as boxes, by its textures (tiles/boxes.h).
	void boxes(const Drawn &tile, video::IVideoDriver *driver);
	// Whether the near world has all of a tile's land (its mask's columns, as of the last frame drawn)
	bool near(const TileKey &key) const;

	const s16 m_water_level;
	const double m_radius; // blocks
	const std::vector<terragen::Atlas::Grid> &m_grids; // the body's (the atlas outlives the view)
	std::unique_ptr<Palette> m_palette;
	std::unique_ptr<Grain> m_grain; // the grain its boxes wear
	std::unique_ptr<Mask> m_mask;
	std::unique_ptr<Tiles> m_tiles; // after the palette it reads, and the mask it asks what the near world has
	std::shared_ptr<DrawState> m_state;
	Mask::Planted m_planted; // (the plants view's: where its plants are drawn)
	irr_ptr<Uniforms> m_uniforms;
	// the land stood as boxes on the GPU (tiles/boxes.h): one buffer of slots every tile's faces are drawn into
	irr_ptr<scene::SMeshBufferLightMap> m_faces;
	irr_ptr<scene::SMeshBufferLightMap> m_smooth_grid; // and one grid of corners, for a smooth tile
	video::SMaterial m_material;
	aabb3f m_box{ -1e7f, -1e7f, -1e7f, 1e7f, 1e7f, 1e7f };

	// settings
	bool m_enabled = true;
	bool m_smooth = false; // far_smooth: tiles past the finest level drawn smooth (Boxes::smooth)
	float m_hold = 1; // far_detail_hold: each coarser level held this much further out, again a level (Eye::hold)
	float m_pixels = 2; // far_voxel_pixels (no more than voxel_pixels): a tile splits while its cells are narrower than this on screen (detail/sight.h)
	bool m_debug_levels = false; // far_view_debug_levels: each tile tinted by its level
	bool m_debug_mask = false;   // far_view_debug_mask: the mask's drops shown, not made
	float m_max = 0; // past the eye's own horizon, it draws no farther than this

	float m_cut = 0;      // blocks
	float m_open = 0;     // blocks: the nearest column the near world doesn't draw
	float m_reach = 0;    // scene units
	float m_range = 0;    // blocks from the eye: what's farther isn't drawn
	bool m_showing = false;
	float m_altitude = 0; // m above the sea
	float m_pace = 0;     // blocks a second: the speed the tiles' detail goes by (splitAt), eased down
	static constexpr float SLOWING = 0.97f; // m_pace kept a frame, slowing
	float m_share = 0;    // 0 in the air's haze .. 1 above the air
	AtlasView *m_view = nullptr; // where it draws the planet, this frame
	ClientMap *m_map = nullptr;  // the near world's, this frame
	v3f m_eye;                   // where it's drawn from then, in blocks
};

} // namespace far
