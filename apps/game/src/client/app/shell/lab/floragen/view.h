// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/common/orbit.h"
#include "src/client/app/shell/lab/floragen/grower.h"
#include "src/client/views/scenes/quads.h"
#include <IEventReceiver.h>
#include <rect.h>
#include <memory>
#include <optional>

namespace video { class IVideoDriver; class ITexture; }

namespace lab::floragen {

/*
	One plant drawn in a box of the window, where the page leaves room: on
	the voxel ground it grew on, beside a figure for scale, and in its size class's box if
	it's given one (red when it grows past it). Framed to the plant; the
	main view's camera is turned and zoomed by the mouse, a thumbnail's held,
	and drawn once into a texture of its own (two dozen trees' quads sent
	every frame would be most of a frame).
*/
class View
{
public:
	enum class Camera { Turned, Held };
	struct Opts
	{
		Camera camera;
	};
	explicit View(Opts opts);
	~View();
	View(const View &) = delete; // (its texture is its own)
	View &operator=(const View &) = delete;

	// Window pixels; an empty box hides it.
	void place(core::recti rect) { m_rect = rect; }
	const core::recti &rect() const { return m_rect; }
	// What it shows; null keeps what it showed (the next is growing).
	void show(std::shared_ptr<const Plant> plant);
	// The size class's box: its half-width and its height, blocks. None: no box.
	struct Cap
	{
		float half, tall;
	};
	void cap(std::optional<Cap> cap)
	{
		m_stale = m_stale || cap.has_value() != m_cap.has_value() || (cap && (cap->half != m_cap->half || cap->tall != m_cap->tall));
		m_cap = cap;
	}
	// Whether what it shows grows past its box.
	bool over() const;
	void draw(video::IVideoDriver *driver);
	// The mouse in its box (a turned camera's): drag turns, the wheel zooms. Whether it took it.
	bool handle(const SEvent &event);

private:
	void frame();
	void scenery();
	// It all, into whatever's drawn to now (its box, or its texture), `size` pixels
	void render(video::IVideoDriver *driver, core::dimension2du size);

	Opts m_opts;
	core::recti m_rect;
	std::shared_ptr<const Plant> m_plant;
	std::optional<Cap> m_cap;
	shell::Quads m_quads, m_land, m_figure;
	Orbit m_orbit;
	float m_fit = 4;    // how far back shows all of it
	v3f m_target{ 0, 1, 0 };
	// a held camera's picture, drawn again only when what's in it changes
	video::IVideoDriver *m_driver = nullptr;
	video::ITexture *m_texture = nullptr; // the driver's
	bool m_stale = true;
};

} // namespace lab::floragen
