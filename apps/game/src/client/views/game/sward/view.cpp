// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/view.h"
#include "src/client/views/game/plants/catalogue.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/render/map/mesh/node_visuals.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/views/game/shadows/dynamicshadowsrender.h"
#include "src/client/views/game/shadows/layer.h"
#include "src/engine/platform/system/log.h"
#include "library/platform/trace/trace.h"
#include "src/client/render/gputime/gputime.h"
#include <ICameraSceneNode.h>
#include <ISceneManager.h>
#include <IVideoDriver.h>

namespace sward {

namespace {

const float SCAN_EVERY = 0.25f; // s between finding the grass anew
const Rings GRASS{ .near = 16, .middle = 40, .reach = 64 };
// (a small plant's sprite is cheap, and the far view paints none: they go further, thinning)
const Rings HERBS{ .near = 11, .middle = 28, .reach = 56 };

} // namespace

View::View(Opts o) :
	scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr),
	fields({ .ndef = o.ndef, .budget = o.budget, .forests = o.catalogue.forests(), .grid = o.grid }),
	m_shadows(o.shadows),
	m_catalogued({ .catalogue = o.catalogue, .reach = GRASS.reach }),
	m_atlas(o.herbs && drawable(o) ? std::make_unique<Atlas>(Atlas::Opts{ .driver = o.smgr->getVideoDriver(),
			.textures = o.textures, .ndef = o.ndef }) : nullptr),
	m_sprites(m_atlas ? std::make_unique<Sprites>(Sprites::Opts{ .driver = o.smgr->getVideoDriver(), .atlas = *m_atlas, .ndef = o.ndef })
			: nullptr),
	m_gpu(grassOf(o, m_catalogued)),
	m_herbs(herbsOf(o, m_atlas.get(), m_sprites.get()))
{
	setAutomaticCulling(scene::EAC_OFF);
}

bool View::drawable(const Opts &o)
{
	if (o.catalogue.instanced() && o.smgr->getVideoDriver()->queryFeature(video::EVDF_NEAR_ARENA))
		return true;
	warningstream << "grass: the driver draws no instances from the GPU (OpenGL 4.3): no grass or small plants drawn"
			<< std::endl;
	return false;
}

// Drawn as the plants are, instanced, swaying (ShaderFeatures::sway); none where the driver does no compute
std::unique_ptr<Gpu> View::grassOf(const Opts &o, Catalogued &source)
{
	if (!o.on || !drawable(o))
		return nullptr;
	video::SMaterial material = *o.catalogue.instanced();
	ShaderFeatures features;
	features.instancing = true;
	features.foliage = true;
	features.sway = true;
	const u32 shader = o.shaders->getShader("object_shader", alpha_mode_to_material_type(ALPHAMODE_OPAQUE), NDT_NORMAL, features);
	material.MaterialType = o.shaders->getShaderInfo(shader).material;
	// (a blade's seen from either side: its beam is four-sided, but a tuft's cheapest drawn both ways)
	material.BackfaceCulling = true;
	return std::make_unique<Gpu>(Gpu::Opts{ .driver = o.smgr->getVideoDriver(), .source = source, .material = material,
			.kind = Fields::Kind::Grass, .rings = GRASS, .name = "Grass" });
}

// Their sprites, alpha-tested, seen from both sides, swaying as the grass does
std::unique_ptr<Gpu> View::herbsOf(const Opts &o, const Atlas *atlas, Sprites *sprites)
{
	if (!atlas || !sprites || !atlas->texture())
		return nullptr;
	video::SMaterial material = *o.catalogue.instanced();
	ShaderFeatures features;
	features.instancing = true;
	features.foliage = true;
	features.sway = true;
	const u32 shader = o.shaders->getShader("object_shader", alpha_mode_to_material_type(ALPHAMODE_CLIP), NDT_PLANTLIKE, features);
	material.MaterialType = o.shaders->getShaderInfo(shader).material;
	material.BackfaceCulling = false;
	material.setTexture(0, atlas->texture());
	material.TextureLayers[0].MinFilter = video::ETMINF_LINEAR_MIPMAP_LINEAR;
	material.TextureLayers[0].MagFilter = video::ETMAGF_NEAREST; // (pixel art up close)
	return std::make_unique<Gpu>(Gpu::Opts{ .driver = o.smgr->getVideoDriver(), .source = *sprites, .material = material,
			.kind = Fields::Kind::Herbs, .rings = HERBS, .name = "Herbs" });
}

void View::update(ClientMap &map, v3s16 offset, v3f camera, float dtime)
{
	TF_ZONE("Grass update");
	m_frame.map = &map;
	m_frame.offset = offset;
	m_frame.camera = camera;
	if (!m_gpu && !m_herbs)
		return;
	m_frame.since_scan += dtime;
	if (fields.scanning() || m_frame.since_scan >= SCAN_EVERY) {
		if (!fields.scanning())
			m_frame.since_scan = 0;
		fields.scan(map, camera, std::max(m_gpu ? GRASS.reach : 0.f, m_herbs ? HERBS.reach : 0.f));
	}
	fields.step(map, camera);
}

void View::OnRegisterSceneNode()
{
	if (IsVisible)
		SceneManager->registerNodeForRendering(this, scene::ESNRP_SOLID);
	ISceneNode::OnRegisterSceneNode();
}

void View::render()
{
	scene::ICameraSceneNode *camera = SceneManager->getActiveCamera();
	if (!m_frame.map || !camera)
		return;
	const Gpu::Frame frame{ .fields = fields, .map = *m_frame.map, .offset = m_frame.offset,
		.eye = camera->getAbsolutePosition(), .frustum = *camera->getViewFrustum() };
	if (m_gpu) {
		gpu::Zone timed("Grass", gpu::Count::Pipeline);
		shadows::layer(m_gpu->material(), m_shadows ? m_shadows->maps() : shadows::Maps{});
		m_gpu->draw(frame);
	}
	if (m_herbs) {
		gpu::Zone timed("Herbs", gpu::Count::Pipeline);
		shadows::layer(m_herbs->material(), m_shadows ? m_shadows->maps() : shadows::Maps{});
		m_herbs->draw(frame);
	}
}

} // namespace sward
