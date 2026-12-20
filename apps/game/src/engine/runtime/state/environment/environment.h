// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

/*
	This class is the game's environment.
	It contains:
	- The map
	- Players
	- Other objects
	- The current time in the game
	- etc.
*/

#include <atomic>
#include <mutex>
#include <optional>
#include <vector>
#include "library/platform/base/irr_v3d.h"
#include "src/engine/platform/util/data/basic_macros.h"
#include "line3d.h"
#include "library/platform/base/irr_aabb3d.h"

class ActiveObject;

class IGameDef;
class Map;
namespace planet { class Atlas; }
struct PointedThing;
class RaycastState;
struct Pointabilities;

class Environment
{
public:
	// Environment will delete the map passed to the constructor
	// start_time: the time of day a new world starts at, of 24000 (world_start_time)
	Environment(IGameDef *gamedef, u32 start_time);
	virtual ~Environment() = default;
	DISABLE_CLASS_COPY(Environment);

	/*
		Step everything in environment.
		- Move players
		- Step mobs
		- Run timers of map
	*/
	virtual void step(f32 dtime) = 0;

	virtual Map &getMap() = 0;

	u32 getDayNightRatio();

	// 0-23999
	virtual void setTimeOfDay(u32 time);
	u32 getTimeOfDay();
	float getTimeOfDayF();

	void stepTimeOfDay(float dtime);

	void setDayCount(u32 days);
	void setTimeOfDaySpeed(float speed);

	void setDayNightRatioOverride(bool enable, u32 value);

protected:
	// Terraverse: the time of day the light follows; the client's solar sky
	// lights the world by where the real sun is (see client/solar.h).
	virtual float lightTimeOfDay(float time_of_day) { return time_of_day; }

public:

	u32 getDayCount();

	/*!
	 * Returns false if the given line intersects with a
	 * non-air node, true otherwise.
	 * \param pos1 start of the line
	 * \param pos2 end of the line
	 * \param p output, position of the first non-air node
	 * the line intersects
	 */
	bool line_of_sight(v3f pos1, v3f pos2, v3s16 *p = nullptr);

	/*!
	 * Gets the objects pointed by the shootline as
	 * pointed things.
	 * If this is a client environment, the local player
	 * won't be returned.
	 * @param[in]  shootline_on_map the shootline for
	 * the test in world coordinates
	 *
	 * @param[out] objects          found objects
	 */
	// What a moving thing near pos (within distance) may hit besides the map, but for itself and its children:
	// each with its box in the world, or none for one to be asked its own. A client's (its objects and its
	// player); the server finds its own (collision.cpp).
	struct Collider { ActiveObject *object; std::optional<aabb3f> box; };
	virtual std::vector<Collider> collidersNear(v3f pos, f32 distance, ActiveObject *self) { return {}; }

	virtual void getSelectedActiveObjects(const core::line3d<f32> &shootline_on_map,
			std::vector<PointedThing> &objects,
			const std::optional<Pointabilities> &pointabilities) = 0;

	/*!
	 * Returns the next node or object the shootline meets.
	 * @param state current state of the raycast
	 * @result output, will contain the next pointed thing
	 */
	// Terraverse: a ray past an atlas's seam (environment.cpp)
	void seamCells(RaycastState *state, Map &map, const planet::Atlas &atlas, v3s16 from, v3s16 np);
	void continueRaycast(RaycastState *state, PointedThing *result);

	// counter used internally when triggering ABMs
	u32 m_added_objects;

	IGameDef *getGameDef() { return m_gamedef; }

protected:
	std::atomic<float> m_time_of_day_speed;

	/*
	 * Below: values managed by m_time_lock
	 */
	// Time of day in milli-hours (0-23999), determines day and night
	u32 m_time_of_day;
	// Time of day in 0...1
	float m_time_of_day_f;
	// Stores the skew created by the float -> u32 conversion
	// to be applied at next conversion, so that there is no real skew.
	float m_time_conversion_skew = 0.0f;
	// Overriding the day-night ratio is useful for custom sky visuals
	bool m_enable_day_night_ratio_override = false;
	u32 m_day_night_ratio_override = 0.0f;
	// Days from the server start, accounts for time shift
	// in game (e.g. /time or bed usage)
	std::atomic<u32> m_day_count;
	/*
	 * Above: values managed by m_time_lock
	 */

	IGameDef *m_gamedef;

private:
	std::mutex m_time_lock;
};
