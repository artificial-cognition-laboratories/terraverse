// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2021 Liso <anlismon@gmail.com>

#include <cmath>

#include "src/client/views/game/shadows/dynamicshadows.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/client/render/map/clientmap.h"
#include "src/client/views/game/camera.h"
#include <ICameraSceneNode.h>
#include <IVideoDriver.h>

using m4f = core::matrix4;

void DirectionalLight::createSplitMatrices(const Camera *cam)
{
	// (which way it looks doesn't matter: the frustum's round the eye)

	// adjusted frustum boundaries
	const float sfFar = adjustDist(future_frustum.zFar, cam->getFovY());
	assert(sfFar - future_frustum.zNear > 0);

	// adjusted camera positions
	v3f cam_pos_world = cam->getPosition();

	// if world position is less than 1 node away from the captured
	// world position then stick to the captured value, otherwise recapture.
	if (cam_pos_world.getDistanceFromSQ(last_cam_pos_world) < BS * BS) {
		cam_pos_world = last_cam_pos_world;
	} else {
		last_cam_pos_world = cam_pos_world;
		moved = true;
	}

	v3f cam_pos_scene = v3f(cam_pos_world.X - cam->getOffset().X * BS,
			cam_pos_world.Y - cam->getOffset().Y * BS,
			cam_pos_world.Z - cam->getOffset().Z * BS);
	// Terraverse: the light's frustum round the eye, whichever way it looks (17 Dec 2026). It was centred a third of
	// the way down the view and sized to the view's corners, and a shadow fades toward the map's edge
	// (shadow_map.glsl's reach): turning moved the edge over shadows that stood still, and they lightened and
	// darkened as the camera turned. A sphere of the shadow range about the eye covers what's seen whichever way.
	const v3f center_scene = cam_pos_scene;
	const v3f center_world = cam_pos_world;
	const float radius = sfFar;
	float length = radius * 3.0f;
	v3f eye_displacement = direction * length;

	// we must compute the viewmat with the position - the camera offset
	// but the future_frustum position must be the actual world position
	v3f eye = center_scene - eye_displacement;
	v3f up(0.0f, 1.0f, 0.0f);
	// eye_displacement and up shall not be collinear
	// At noon, light points straight down, the "up" vector can be anything
	// that is not along the up axis
	if (core::equals(eye_displacement.crossProduct(up).getLengthSQ(), 0.f))
		up = v3f(1.0f, 0.0f, 0.0f);
	future_frustum.player = cam_pos_scene;
	future_frustum.position = center_world - eye_displacement;
	future_frustum.length = length;
	future_frustum.radius = radius;
	future_frustum.ViewMat.buildCameraLookAtMatrixLH(eye, center_scene, up);
	future_frustum.ProjOrthMat.buildProjectionMatrixOrthoLH(radius, radius,
			0.0f, length, false);
}

DirectionalLight::DirectionalLight(const u32 shadowMapResolution,
		const v3f &position, video::SColorf lightColor,
		f32 farValue) :
		diffuseColor(lightColor),
		farPlane(farValue), mapRes(shadowMapResolution), pos(position)
{}

void DirectionalLight::updateCameraOffset(const Camera *cam)
{
	if (future_frustum.zFar == 0.0f) // not initialized
		return;
	createSplitMatrices(cam);
	should_update_map_shadow = true;
	dirty = true;
}

void DirectionalLight::updateFrustum(const Camera *cam, Client *client)
{
	if (dirty)
		return;

	auto &client_map = client->getEnv().getClientMap();

	float zNear = cam->getCameraNode()->getNearValue();
	float zFar = getMaxFarValue();
	if (!client_map.getControl().range_all)
		zFar = std::min(zFar, client_map.getControl().wanted_range * BS);

	///////////////////////////////////
	// update splits near and fars
	future_frustum.zNear = zNear;
	future_frustum.zFar = zFar;

	// update shadow frustum
	createSplitMatrices(cam);
	// get the draw list for shadows
	// Terraverse (sprint 163): round the frustum being drawn (the future's), never the one shown: the blocks round where
	// the eye had moved to were left out of the map drawn for it
	client_map.updateDrawListShadow(future_frustum.position, getDirection(),
		future_frustum.radius, future_frustum.length);
	should_update_map_shadow = true;
	dirty = true;
}

void DirectionalLight::commitFrustum()
{
	if (!dirty)
		return;

	shadow_frustum = future_frustum;
	dirty = false;
}

void DirectionalLight::setDirection(v3f dir)
{
	direction = -dir;
	direction.normalize();
}

v3f DirectionalLight::getPosition() const
{
	return shadow_frustum.position;
}

v3f DirectionalLight::getPlayerPos() const
{
	return shadow_frustum.player;
}

v3f DirectionalLight::getFuturePlayerPos() const
{
	return future_frustum.player;
}

const m4f &DirectionalLight::getViewMatrix() const
{
	return shadow_frustum.ViewMat;
}

const m4f &DirectionalLight::getProjectionMatrix() const
{
	return shadow_frustum.ProjOrthMat;
}

const m4f &DirectionalLight::getFutureViewMatrix() const
{
	return future_frustum.ViewMat;
}

const m4f &DirectionalLight::getFutureProjectionMatrix() const
{
	return future_frustum.ProjOrthMat;
}

m4f DirectionalLight::getViewProjMatrix()
{
	return shadow_frustum.ProjOrthMat * shadow_frustum.ViewMat;
}
