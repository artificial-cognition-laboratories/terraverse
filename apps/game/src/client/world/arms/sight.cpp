// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/arms/sight.h"

#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/figure.h"
#include "src/client/world/session/client.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/runtime/state/map/raycast.h"
#include "src/engine/platform/util/math/numeric.h"

namespace arms {

namespace {
constexpr float HAND = 0.6f; // nodes ahead of the eyes a shot leaves from when nothing's held to leave from
}

Sight::Aim Sight::of(v3f eye, v3f look, v3s16 camera_offset) const
{
	ClientEnvironment &env = o.client.getEnv();
	LocalPlayer *player = env.getLocalPlayer();
	GenericCAO *body = player->getCAO();
	// what's under the crosshair: the first thing along the camera's ray that isn't the body itself
	RaycastState ray(core::line3d<f32>(eye, eye + look * RANGE * BS), true, false, std::nullopt);
	v3f target = eye + look * RANGE * BS;
	for (PointedThing p;;) {
		env.continueRaycast(&ray, &p);
		if (p.type == POINTEDTHING_NOTHING)
			break;
		if (p.type == POINTEDTHING_OBJECT && body && p.object_id == body->getId())
			continue;
		target = p.intersection_point;
		break;
	}
	// from the muzzle of what's held, as it's drawn this frame
	std::optional<v3f> tip = body && body->figure() ? body->figure()->heldTip() : std::nullopt;
	const v3f from = tip ? *tip + intToFloat(camera_offset, BS) : player->getEyePosition() + look * HAND * BS;
	v3f dir = target - from;
	if (dir.getLengthSQ() < 1e-4f)
		dir = look;
	return { .from = from / BS, .dir = dir.normalize() };
}

} // namespace arms
