// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/sward/view.h"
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

} // namespace

View::View(Opts o) :
	scene::ISceneNode(o.smgr->getRootSceneNode(), o.smgr),
	fields({ .ndef = o.ndef, .budget = o.budget, .forests = o.catalogue.forests() }),
	m_shadows(o.shadows),
	m_gpu(gpuOf(o))
{
	setAutomaticCulling(scene::EAC_OFF);
}

// Drawn as the plants are, instanced, swaying (ShaderFeatures::sway); none where the driver does no compute
std::unique_ptr<Gpu> View::gpuOf(const Opts &o)
{
	video::IVideoDriver *driver = o.smgr->getVideoDriver();
	if (!o.on)
		return nullptr;
	if (!o.catalogue.instanced() || !driver->queryFeature(video::EVDF_NEAR_ARENA)) {
		warningstream << "grass: the driver draws no instances from the GPU (OpenGL 4.3): no grass is drawn" << std::endl;
		return nullptr;
	}
	video::SMaterial material = *o.catalogue.instanced();
	ShaderFeatures features;
	features.instancing = true;
	features.foliage = true;
	features.sway = true;
	const u32 shader = o.shaders->getShader("object_shader", alpha_mode_to_material_type(ALPHAMODE_OPAQUE), NDT_NORMAL, features);
	material.MaterialType = o.shaders->getShaderInfo(shader).material;
	// (a blade's seen from either side: its beam is four-sided, but a tuft's cheapest drawn both ways)
	material.BackfaceCulling = true;
	return std::make_unique<Gpu>(Gpu::Opts{ /*driver*/ driver, /*catalogue*/ o.catalogue, /*material*/ material });
}

void View::update(ClientMap &map, v3s16 offset, v3f camera, float dtime)
{
	TF_ZONE("Grass update");
	m_frame.map = &map;
	m_frame.offset = offset;
	m_frame.camera = camera;
	if (!m_gpu)
		return;
	m_frame.since_scan += dtime;
	if (fields.scanning() || m_frame.since_scan >= SCAN_EVERY) {
		if (!fields.scanning())
			m_frame.since_scan = 0;
		fields.scan(map, camera, Gpu::REACH);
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
	if (!m_gpu || !m_frame.map)
		return;
	gpu::Zone timed("Grass");
	shadows::layer(m_gpu->material(), m_shadows ? m_shadows->maps() : shadows::Maps{});
	scene::ICameraSceneNode *camera = SceneManager->getActiveCamera();
	if (!camera)
		return;
	m_gpu->draw({ /*fields*/ fields, /*map*/ *m_frame.map, /*offset*/ m_frame.offset, /*eye*/ camera->getAbsolutePosition(),
			/*frustum*/ *camera->getViewFrustum() });
}

} // namespace sward
