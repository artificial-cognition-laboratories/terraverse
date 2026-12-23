// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/sward/atlas.h"
#include "src/client/views/game/sward/catalogued.h"
#include "src/client/views/game/sward/fields.h"
#include "src/client/views/game/sward/gpu.h"
#include "src/client/views/game/sward/sprites.h"
#include <ISceneNode.h>
#include <memory>

class ClientMap;
class IShaderSource;
class ShadowRenderer;

namespace sward {

/*
	The grass (sprint 170): the module's door. Every sward the map's blocks
	keep near the camera, laid out as tufts (Fields) and drawn on the GPU at
	a detail and thickness its distance picks (Gpu), from meshes the plant
	catalogue makes (Catalogued); and the small plants the block mesher hands
	over (Herb, 2026-12-23), the same way, from their sprites (Atlas, Sprites).
	Never part of a map block's mesh. Only where the driver does compute
	(OpenGL 4.3): elsewhere there's no grass, and the log says so.
*/
class View : public scene::ISceneNode
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
		IShaderSource *shaders;
		ITextureSource *textures; // the small plants' pictures (Atlas)
		const NodeDefManager *ndef;
		MeshGrid grid;
		frame::Budget &budget;
		plants::Catalogue &catalogue; // its meshes' maker (the plants')
		ShadowRenderer *shadows;      // the shadows read where it's drawn (none: shadows off)
		bool on;                      // drawn at all (the `grass` setting: off to measure without it)
		bool herbs;                   // the small plants drawn here (`herbs_instanced`: else in the blocks' meshes)
	};
	explicit View(Opts o);

	// A frame: the map, where the scene's origin is (nodes), and the camera (nodes)
	void update(ClientMap &map, v3s16 offset, v3f camera, float dtime);

	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

	Fields fields;

private:
	// whether the driver draws what a Gpu does (OpenGL 4.3); the log says so if not
	static bool drawable(const Opts &o);
	static std::unique_ptr<Gpu> grassOf(const Opts &o, Catalogued &source);
	static std::unique_ptr<Gpu> herbsOf(const Opts &o, const Atlas *atlas, Sprites *sprites);
	ShadowRenderer *m_shadows;
	Catalogued m_catalogued;
	std::unique_ptr<Atlas> m_atlas;     // (none: the small plants aren't drawn here)
	std::unique_ptr<Sprites> m_sprites;
	std::unique_ptr<Gpu> m_gpu;         // the grass (none: off, or the driver can't)
	std::unique_ptr<Gpu> m_herbs;       // the small plants (none: as m_atlas)
	struct Frame
	{
		ClientMap *map = nullptr;
		v3s16 offset;
		v3f camera;
		float since_scan = 1e9f;
	} m_frame;
	aabb3f m_box{ v3f(-1e7f), v3f(1e7f) };
};

} // namespace sward
