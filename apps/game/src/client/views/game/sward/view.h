// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/game/sward/fields.h"
#include "src/client/views/game/sward/gpu.h"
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
	catalogue makes. Never part of a map block's mesh. Only where the driver
	does compute (OpenGL 4.3): elsewhere there's no grass, and the log says so.
*/
class View : public scene::ISceneNode
{
public:
	struct Opts
	{
		scene::ISceneManager *smgr;
		IShaderSource *shaders;
		const NodeDefManager *ndef;
		frame::Budget &budget;
		plants::Catalogue &catalogue; // its meshes' maker (the plants')
		ShadowRenderer *shadows;      // the shadows read where it's drawn (none: shadows off)
		bool on;                      // drawn at all (the `grass` setting: off to measure without it)
	};
	explicit View(Opts o);

	// A frame: the map, where the scene's origin is (nodes), and the camera (nodes)
	void update(ClientMap &map, v3s16 offset, v3f camera, float dtime);

	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

	Fields fields;

private:
	static std::unique_ptr<Gpu> gpuOf(const Opts &o);
	ShadowRenderer *m_shadows;
	std::unique_ptr<Gpu> m_gpu; // (none: the driver can't)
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
