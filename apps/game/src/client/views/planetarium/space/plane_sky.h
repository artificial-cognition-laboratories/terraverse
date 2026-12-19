// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/planetarium/globe/air.h"
#include "src/client/views/planetarium/space/sky.h"
#include "src/engine/render/shaders/daylight.h"
#include <ISceneNode.h>
#include <memory>
#include <optional>

class Camera;
class IShaderSource;
namespace terragen { class System; }

namespace planetarium {

/*
	The sky over a plane world (a disc or a cube, sprint 188): no star system, so a nominal sun crossing a flat
	sky by the world's clock, risen at 6 in the east, set at 18 in the west (as the server's clock reads it there,
	world/clock.cpp), at a middling latitude so noon's sun stands south and high, not overhead. The air is the
	home world's, drawn and lighting the world as a planet's does (Sky): the light outdoors, the fog's colour,
	the sun's way for shadows. Stars, the Moon and other bodies are a sphere's: none here.

	Main thread only: made, updated and drawn there.
*/
class PlaneSky : public scene::ISceneNode
{
public:
	PlaneSky(scene::ISceneManager *smgr, IShaderSource *ssrc);
	~PlaneSky();

	// `time`: the day's share gone, 0 to 1 (the engine's time of day)
	void update(const Camera &camera, float time);

	std::optional<video::SColor> fog() const { return m_air.horizon(); }
	const std::optional<Sky::Light> &light() const { return m_light; }
	const std::optional<Daylight> &daylight() const { return m_daylight; }

	void OnRegisterSceneNode() override;
	void render() override;
	const aabb3f &getBoundingBox() const override { return m_box; }

private:
	std::unique_ptr<const terragen::System> m_system; // a home system's, nominal: its star and its air
	Air m_air;
	std::optional<Air::View> m_sight;
	std::optional<Sky::Light> m_light;
	std::optional<Daylight> m_daylight;
	aabb3f m_box{ -1e7f, -1e7f, -1e7f, 1e7f, 1e7f, 1e7f };
};

} // namespace planetarium
