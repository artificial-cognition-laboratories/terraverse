// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/shell/lab/common/orbit.h"
#include "src/client/render/effects/draw.h"
#include "src/client/render/shaders/shader.h"
#include "src/client/views/scenes/quads.h"
#include "library/render/effects/effects.h"
#include <IEventReceiver.h>
#include <rect.h>
#include <memory>
#include <optional>

namespace video { class IVideoDriver; }

namespace lab::effects_lab {

// What the effects are seen against: a dark night, to judge their own light; a day's meadow, to judge them in
// the world's
enum class Scene { Night, Day };

/*
	Where the effects lab's effects play: a floor of blocks with a low wall to bounce off, under a camera the
	mouse turns round its middle, in the box of the window the page leaves. A click on the floor says where.
*/
class Stage
{
public:
	Stage();

	// Window pixels; an empty box hides it.
	void place(core::recti rect) { m_rect = rect; }
	void scene(Scene s);
	// The blocks voxels bounce off
	const effects::Solid &solid() const { return m_solid; }
	void draw(video::IVideoDriver *driver, const effects::Effects &fx);
	// The mouse in its box: whether it took it
	bool handle(const SEvent &event);
	// Where on the floor the last click was, once
	std::optional<v3f> clicked() { return std::exchange(m_clicked, std::nullopt); }

private:
	void lay();

	core::recti m_rect;
	Scene m_scene = Scene::Night;
	effects::Solid m_solid;
	Orbit m_orbit;
	shell::Quads m_floor;
	std::unique_ptr<IWritableShaderSource> m_shaders;
	std::unique_ptr<EffectsDraw> m_draw; // made with the first frame's driver
	std::optional<v3f> m_clicked;
	u64 m_version = 0;
};

} // namespace lab::effects_lab
