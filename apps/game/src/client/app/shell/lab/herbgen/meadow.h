// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/common/orbit.h"
#include "src/client/views/scenes/quads.h"
#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include <IEventReceiver.h>
#include <rect.h>
#include <vector>

namespace video { class IVideoDriver; class ITexture; }

namespace lab::herbgen {

/*
	A herb drawn as the game draws it, where the page leaves room: each sprite two crossed quads, its cell wide and
	its stage tall, on a patch of turf marked in quarters, a figure beside for scale. One plant, a field of them at a
	stage, or a row of each stage, oldest at the back. The camera's turned and zoomed by the mouse. Its sprites are
	textures of the driver's, made when it's next drawn and let go when it shows another herb or goes.
*/
class Meadow
{
public:
	enum class Layout : uint8_t { Single, Field, Rows };
	Meadow();
	~Meadow(); // (its textures are the driver's, given back)
	Meadow(const Meadow &) = delete;
	Meadow &operator=(const Meadow &) = delete;

	// Window pixels; an empty box hides it.
	void place(core::recti rect) { m_rect = rect; }
	// What it shows: a herb's stages, each painted, laid out so, `stage` the one a single plant or a field shows
	struct Show
	{
		::herbgen::Herb herb;
		std::vector<::herbgen::Stage> stages;
		std::vector<::herbgen::Image> sprites; // a stage's each
		Layout layout = Layout::Single;
		int stage = 0;
	};
	void show(Show s);
	void draw(video::IVideoDriver *driver);
	// The mouse in its box: drag turns, the wheel zooms. Whether it took it.
	bool handle(const SEvent &event);

private:
	// a sprite standing somewhere: which stage, its foot, how it's turned
	struct Standing
	{
		int stage;
		v3f foot;
		float turn;
	};
	void lay();
	void textures(video::IVideoDriver *driver);

	core::recti m_rect;
	Show m_show;
	std::vector<Standing> m_standing;
	shell::Quads m_land, m_figure;
	Orbit m_orbit;
	float m_fit = 3;
	v3f m_target{ 0, 0.5f, 0 };
	video::IVideoDriver *m_driver = nullptr;
	std::vector<video::ITexture *> m_textures; // the driver's, a stage's each
	bool m_stale = true;                       // its textures are another herb's
	u64 m_version = 0;
};

} // namespace lab::herbgen
