// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/shots/shots.h"
#include "library/platform/trace/trace.h"
#include "src/client/world/objects/localplayer.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include <sstream>

std::optional<Shots::Pose> Shots::step(const LocalPlayer &player, float dtime)
{
	if (done())
		return std::nullopt;
	m_time += dtime;
	if (m_time < o.settle)
		return std::nullopt;
	if (m_next == pictures()) { // the last picture's frame is drawn
		m_next++;
		if (o.report)
			o.report(m_since);
		return std::nullopt;
	}
	if (!m_at) {
		m_stood = player.getPosition();
		m_at = m_stood + v3f(0, o.over * BS, 0);
		m_since = trace::now();
	}
	if (o.moving) { // a picture every `every` frames (one each, every frame, came out black by turns), moved a 60th of a
		// second's worth each frame however long it took: a picture's frame is slow, and by its time it jumped
		const float yaw = o.views[0].yaw * core::DEGTORAD;
		m_at = *m_at + v3f(-std::sin(yaw), 0, std::cos(yaw)) * (o.moving->walk * BS / 60.f);
		m_turned += o.moving->turn / 60.f;
		if (++m_frame % o.moving->every == 0) {
			o.shot();
			m_next++;
		}
		return Pose{ *m_at, View{ o.views[0].yaw + m_turned, o.views[0].pitch }, o.camera };
	}
	// each view's held for `hold`, its picture asked for on its last frame (drawn as it's still turned there)
	const View view = o.views[m_next];
	if ((size_t)((m_time - o.settle) / o.hold) > m_next) {
		o.shot();
		m_next++;
	}
	// an eye given: the body put under it, so the camera's where it was asked
	const v3f at = view.eye ? m_stood + *view.eye * BS - player.getEyeOffset() : *m_at;
	return Pose{ at, view, o.camera };
}

std::vector<Shots::View> Shots::parseViews(const std::string &spelled)
{
	std::vector<View> views;
	std::istringstream each(spelled);
	std::string one;
	while (std::getline(each, one, ',')) {
		std::istringstream in(one);
		View v;
		if (!(in >> v.yaw >> v.pitch))
			throw BaseException("look_views: \"" + one + "\" isn't \"yaw pitch\" (degrees) or \"yaw pitch x y z\"");
		if (v3f eye; in >> eye.X) {
			if (!(in >> eye.Y >> eye.Z))
				throw BaseException("look_views: \"" + one + "\" has an eye with fewer than three numbers");
			v.eye = eye;
		}
		views.push_back(v);
	}
	if (views.empty())
		throw BaseException("look_views: no views in \"" + spelled + "\"");
	return views;
}
