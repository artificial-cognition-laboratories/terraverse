// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <functional>
#include <optional>
#include <string>

class ClientMap;
class LocalPlayer;
class NodeDefManager;

/*
	A fixed flight for measuring (`perf_flight` in the config, as `bun perf:flora`
	runs it): from where the player first stands, held still while the world
	round it loads, then a circle round it a few nodes over the ground at a
	steady pace, and the frames' report written at the end. The same world
	flies the same path, so its frame times compare run to run.
*/
class Flight
{
public:
	struct Opts
	{
		const NodeDefManager *ndef;
		std::function<std::string()> report; // writes the frames' report; its path
		std::function<void()> shot;          // a picture of this frame (the config's screenshot_path)
		float settle = 30;  // s held still first, while the world loads
		float seconds = 40; // s flown
		float radius = 48;  // nodes round where it starts
		float speed = 6;    // nodes a second
		float over = 4;     // nodes over the ground
		int shots = 4;      // pictures along the way, the first as it sets off
	};
	explicit Flight(Opts o) : o(std::move(o)) {}

	// Where the camera is (nodes ×BS, the player's position) and looks (degrees), while it flies
	struct Pose
	{
		v3f position;
		float yaw, pitch;
	};
	// This frame's pose; none while it settles, and once it's done (the report's written: the game ends)
	std::optional<Pose> step(LocalPlayer &player, ClientMap &map, float dtime);
	bool done() const { return m_done; }

private:
	Opts o;
	std::optional<v3f> m_origin; // nodes
	float m_time = 0;
	std::optional<float> m_height; // nodes: the ground's, smoothed
	bool m_done = false;
	int m_shot = 0; // pictures taken
	std::optional<float> groundAt(ClientMap &map, v3f at) const;
};
