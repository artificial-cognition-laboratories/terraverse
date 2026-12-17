// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/common/orbit.h"
#include "src/client/views/planetarium/camera.h"
#include <IVideoDriver.h>
#include <algorithm>
#include <cmath>

namespace lab {

namespace {
constexpr float TURN = 0.008f;              // radians a pixel dragged
constexpr float LEAST = 0.1f, MOST = 4.f;   // the zoom's range
constexpr float NEAR = 0.05f, FAR = 400.f;  // m
constexpr int SLACK = 4;                    // pixels a click may slip and still be one
} // namespace

bool Orbit::handle(const SEvent &event, const core::recti &rect)
{
	if (event.EventType != EET_MOUSE_INPUT_EVENT || rect.getArea() <= 0)
		return false;
	const v2s32 at(event.MouseInput.X, event.MouseInput.Y);
	const bool inside = rect.isPointInside(at);
	switch (event.MouseInput.Event) {
	case EMIE_LMOUSE_PRESSED_DOWN:
		if (!inside)
			return false;
		m_dragging = true;
		m_mouse = m_pressed = at;
		m_moved = false;
		return true;
	case EMIE_LMOUSE_LEFT_UP: {
		const bool was = m_dragging;
		m_dragging = false;
		if (was && !m_moved)
			m_clicked = at;
		return was;
	}
	case EMIE_MOUSE_MOVED:
		if (m_dragging) {
			m_moved = m_moved || std::abs(at.X - m_pressed.X) + std::abs(at.Y - m_pressed.Y) > SLACK;
			m_yaw += (at.X - m_mouse.X) * TURN;
			m_pitch = std::clamp(m_pitch + (at.Y - m_mouse.Y) * TURN, m_opts.lowest, 1.5f);
		}
		m_mouse = at;
		return m_dragging;
	case EMIE_MOUSE_WHEEL:
		if (!inside)
			return false;
		m_zoom = std::clamp(m_zoom * std::pow(0.9f, event.MouseInput.Wheel), LEAST, MOST);
		return true;
	default:
		return false;
	}
}

void Orbit::look(video::IVideoDriver *driver, v3f target, float fit, float aspect, float turn) const
{
	core::matrix4 view;
	view.buildCameraLookAtMatrixLH(eye(target, fit, turn), target, v3f(0, 1, 0));
	driver->setTransform(video::ETS_PROJECTION, planetarium::OrbitCamera::perspective(aspect, NEAR, FAR, m_opts.fov));
	driver->setTransform(video::ETS_VIEW, view);
	driver->setTransform(video::ETS_WORLD, core::IdentityMatrix);
}

Orbit::Ray Orbit::ray(v2s32 pixel, const core::recti &rect, v3f target, float fit, float turn) const
{
	const v3f from = eye(target, fit, turn);
	const v3f ahead = (target - from).normalize();
	const v3f right = v3f(0, 1, 0).crossProduct(ahead).normalize(); // (left-handed, as look()'s)
	const v3f up = ahead.crossProduct(right);
	const float w = float(std::max(1, rect.getWidth())), h = float(std::max(1, rect.getHeight()));
	const float x = 2 * (pixel.X - rect.UpperLeftCorner.X + 0.5f) / w - 1, y = 1 - 2 * (pixel.Y - rect.UpperLeftCorner.Y + 0.5f) / h;
	const float half = std::tan(m_opts.fov / 2);
	return Ray{ from, (ahead + right * (x * half * w / h) + up * (y * half)).normalize() };
}

v3f Orbit::eye(v3f target, float fit, float turn) const
{
	const float yaw = m_yaw + turn, d = fit * m_zoom;
	return target + v3f(std::cos(m_pitch) * std::sin(yaw), std::sin(m_pitch), std::cos(m_pitch) * std::cos(yaw)) * d;
}

} // namespace lab
