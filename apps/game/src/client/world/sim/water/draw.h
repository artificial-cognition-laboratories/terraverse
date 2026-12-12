// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/world/sim/water/grid.h"
#include "src/client/world/sim/water/inspect.h"
#include "src/client/world/sim/water/types.h"
#include "irr_ptr.h"
#include <SMaterial.h>
#include <algorithm>
#include <memory>
#include <vector>
#include <CMeshBuffer.h>

class ClientMap;
class IShaderSource;
class IShaderUniformSetterRC;
class NodeDefManager;
namespace scene { class ISceneManager; }
namespace video { class ITexture; class IVideoDriver; }

namespace liquids {

class Grid;

/*
	Draws the grid on the GPU (GL 3): each column's top and ground in a float
	texture, raised by liquid_shader over a tile's shape of columns; a level
	tile as one quad. Each top sits on a sixteenth and moves only when its
	water's well past it, so still water is still on screen; it's lit by its
	surface unsnapped and its current (sprint 169: water.glsl).
*/
class Draw
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
		IShaderSource *shaders;
		const NodeDefManager &ndef;
		Grid &grid;
		const video::SMaterial &material; // the flat layer's, which this one's is made from
		const Look &look;                 // what it's drawn as (the debugger's)
	};
	explicit Draw(Opts o);
	~Draw();
	Draw(const Draw &) = delete;
	Draw &operator=(const Draw &) = delete;

	// The grid moved: its texels are written again as its tiles are drawn
	void moved();
	// Its tiles' texels as their tops move, from the grid alone (the water's thread)
	void texels();
	// On the main thread, the water's thread idle: the light of the tiles drawn anew (read from the map), the texels
	// uploaded, and the grid's tiles as they are kept to be drawn from while the next job runs
	void collect(ClientMap &map);
	void render(video::IVideoDriver *driver, v3s16 offset);

private:
	bool settle(int t);
	std::array<float, 3> colourOf(const Tile &tile, Kind kind) const;
	void surfaceTexels(int t);
	void tileTexels(int t);

	scene::ISceneManager *m_smgr;
	const NodeDefManager &m_ndef;
	Grid &m_grid;
	const Look &m_look;
	std::vector<Kind> m_kinds; // per tile: its water's, as last drawn (the Kinds view)
	std::vector<int> m_unlit;  // tiles drawn anew whose light's to be read from the map (collect)
	// What render draws: the grid's as it was collected (the water's thread changes the grid meanwhile)
	struct Shown
	{
		bool placed = false;
		v3s16 origin;
		std::vector<Tile> tiles;
		std::vector<Kind> kinds;
	} m_shown;
	video::ITexture *m_heights = nullptr;
	std::vector<float> m_texels;
	video::ITexture *m_currents = nullptr; // per column its water's current (x, z), nodes/s: what carries its ripples
	std::vector<float> m_current_texels;
	// The texture's rows written since the last upload (columns' z), [lo, hi): only those uploaded. Ripples on one pond
	// uploaded the whole texture each frame (1.6 MB).
	int m_rows_lo = 0, m_rows_hi = 0;
	void dirty(int lo, int hi) { m_rows_lo = m_rows_hi > m_rows_lo ? std::min(m_rows_lo, lo) : lo; m_rows_hi = std::max(m_rows_hi, hi); }
	void dirtyTile(int t);
	scene::SMeshBuffer *m_shape = nullptr; // a tile's columns: a top and four sides each
	scene::SMeshBuffer *m_whole = nullptr; // a level tile: one top
	video::SMaterial m_material;
	std::shared_ptr<struct WaterDraw> m_draw;
	irr_ptr<IShaderUniformSetterRC> m_uniforms;
};

} // namespace liquids
