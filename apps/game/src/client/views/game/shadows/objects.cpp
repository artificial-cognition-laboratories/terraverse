// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/shadows/objects.h"
#include <SMaterial.h>

ObjectShadows::ObjectShadows(Opts o) : m_driver(o.driver) {}

// (sprint 161: without it, a figure's limbs read an empty layer as full shade)
void ObjectShadows::receive(const std::vector<NodeToApply> &nodes, const shadows::Maps &maps)
{
	std::function<void(scene::ISceneNode *)> tree = [&](scene::ISceneNode *node) {
		node->forEachMaterial([&maps](video::SMaterial &mat) { shadows::layer(mat, maps); });
		for (scene::ISceneNode *child : node->getChildren())
			tree(child);
	};
	for (const NodeToApply &node : nodes)
		tree(node.node);
}

void ObjectShadows::cast(const std::vector<NodeToApply> &nodes, const Depth &depth, v3f centre, float reach)
{
	for (const NodeToApply &node : nodes)
		if (node.shadowMode != ESM_RECEIVE && node.node->isVisible())
			castTree(node.node, depth);
	// (sprint 160: the plants' crowns, drawn as they're drawn: instanced)
	if (m_caster.cast)
		m_caster.cast({ /*centre*/ centre, /*reach*/ reach, /*depth*/ depth.instanced });
}

void ObjectShadows::again(video::E_MATERIAL_TYPE type)
{
	if (m_caster.again)
		m_caster.again(type);
}

// A node and its visible parts, each material drawn by the depth shader for the pass and then put back as it was
void ObjectShadows::castTree(scene::ISceneNode *node, const Depth &depth)
{
	struct Was
	{
		video::E_MATERIAL_TYPE type;
		bool backface_culling;
		bool frontface_culling;
		video::ITexture *shadow;
	};
	const bool skinned = node->getType() == scene::ESNT_ANIMATED_MESH && depth.skinned != video::EMT_INVALID;
	const u32 count = node->getMaterialCount();
	std::vector<Was> was;
	was.reserve(count);
	for (u32 m = 0; m < count; m++) {
		video::SMaterial &mat = node->getMaterial(m);
		was.push_back({ mat.MaterialType, mat.BackfaceCulling, mat.FrontfaceCulling,
				mat.TextureLayers[shadows::SUN_LAYER].Texture });
		// (never the map being drawn: bound, the frame's shadows came out garbage once a figure's limbs cast)
		mat.TextureLayers[shadows::SUN_LAYER].Texture = nullptr;
		mat.MaterialType = skinned ? depth.skinned : depth.plain;
		// (their near sides, as Luanti cast them)
		mat.BackfaceCulling = true;
		mat.FrontfaceCulling = false;
	}

	m_driver->setTransform(video::ETS_WORLD, node->getAbsoluteTransformation());
	node->render();

	for (u32 m = 0; m < count; m++) {
		video::SMaterial &mat = node->getMaterial(m);
		mat.MaterialType = was[m].type;
		mat.BackfaceCulling = was[m].backface_culling;
		mat.FrontfaceCulling = was[m].frontface_culling;
		mat.TextureLayers[shadows::SUN_LAYER].Texture = was[m].shadow;
	}
	for (scene::ISceneNode *child : node->getChildren())
		if (child->isVisible())
			castTree(child, depth);
}
