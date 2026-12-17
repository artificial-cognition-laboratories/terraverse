// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <IEventReceiver.h>
#include <rect.h>
#include <optional>
#include <utility>

namespace video { class IVideoDriver; }

namespace lab {

/*
	A lab view's camera turned round what it shows: dragged round and up by
	the mouse in its box, zoomed by the wheel. A held one (a thumbnail's) is
	never handed the mouse. It looks from `fit` away (what shows all of it),
	scaled by its zoom.
*/
class Orbit
{
public:
	struct Opts
	{
		float yaw, pitch; // radians, where it starts: yaw 0 looks from +z
		float lowest;     // the pitch it may be dragged down to
		float fov;        // radians, vertically
	};
	explicit Orbit(Opts opts) : m_opts(opts), m_yaw(opts.yaw), m_pitch(opts.pitch) {}

	// The mouse in `rect`: whether it took it. A press let go where it was pressed is a click, not a drag.
	bool handle(const SEvent &event, const core::recti &rect);
	// The last click's window pixel, once.
	std::optional<v2s32> clicked() { return std::exchange(m_clicked, std::nullopt); }
	// Its projection and view set on the driver, looking at `target` from `fit` (×zoom) away, its yaw
	// turned by `turn` more (a view that follows what it shows round).
	void look(video::IVideoDriver *driver, v3f target, float fit, float aspect, float turn = 0) const;
	// The ray through a window pixel in `rect`, looking as look() does: where it starts, and its way (a unit).
	struct Ray
	{
		v3f from, way;
	};
	Ray ray(v2s32 pixel, const core::recti &rect, v3f target, float fit, float turn = 0) const;

private:
	Opts m_opts;
	float m_yaw, m_pitch, m_zoom = 1;
	bool m_dragging = false;
	v2s32 m_mouse, m_pressed;
	bool m_moved = false; // since it was pressed, past a click's slack
	std::optional<v2s32> m_clicked;
	v3f eye(v3f target, float fit, float turn) const;
};

} // namespace lab
