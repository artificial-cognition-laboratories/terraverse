// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

class LocalPlayer;

/*
	Fixed pictures for judging the look (`look_shots` in the config, as `bun shots:look`
	runs it): the player held where it first stands while the world round it loads, then
	lifted a little and turned to each view in turn, a picture of each once it's held there a
	moment, and the game ended. The same world, place and time of day give the same pictures,
	so a change to the light is seen against the last.
*/
class Shots
{
public:
	struct View
	{
		float yaw, pitch; // degrees
		// Where the eye is, nodes from where the player stood as it settled (terra view --render: a scene's named
		// views, the player put at its origin); none: lifted `over` where it stood
		std::optional<v3f> eye = std::nullopt;
	};
	// Seen from the eye, or over the shoulder (CAMERA_MODE_SHOULDER) (sprint 161: the figure's light)
	enum class Camera { First, Third };
	struct Opts
	{
		std::function<void()> shot; // a picture of this frame (the config's screenshot_path)
		// once the last's taken, what the views cost: a perf report of the frames from the first view on
		// (trace::now()'s clock); none: not measured
		std::function<void(u64 since)> report;
		float settle = 30; // s held still first, while the world loads
		float hold = 1.5f; // s held on each view before its picture (the far view and the shadows catch up)
		float over = 6;    // nodes it's lifted over where it stood: held in the air, no stance turns the camera
		std::vector<View> views = { { 0, 12 }, { 90, 12 }, { 180, 12 }, { 270, 12 }, { 45, 40 } };
		Camera camera = Camera::First;
		// Moving instead (sprint 163: what changes from frame to frame): from the first view, carried along its yaw
		// at `walk` nodes/s and turned `turn` degrees/s (at 60 frames a second), `frames` pictures, one every `every` frames; none: held still
		struct Moving
		{
			float walk = 0, turn = 0;
			size_t frames = 0;
			u32 every = 2; // frames a picture (a picture's frame is slow: few, to measure what moving costs)
		};
		std::optional<Moving> moving;
	};
	// Views as a setting spells them: "yaw pitch, yaw pitch, ..." (degrees), each with its eye after if it has one
	// ("yaw pitch x y z"). Throws on anything else.
	static std::vector<View> parseViews(const std::string &spelled);
	explicit Shots(Opts o) : o(std::move(o)) {}

	// Where the camera is (nodes ×BS, the player's position) and looks
	struct Pose
	{
		v3f position;
		View view;
		Camera camera;
	};
	// This frame's pose; none while it settles, and once every picture's taken (the game ends)
	std::optional<Pose> step(const LocalPlayer &player, float dtime);
	bool done() const { return m_next > pictures(); }

private:
	size_t pictures() const { return o.moving ? o.moving->frames : o.views.size(); }
	Opts o;
	float m_time = 0;
	std::optional<v3f> m_at; // ×BS: where it's held
	v3f m_stood;             // ×BS: where it stood as it settled
	u64 m_since = 0; // trace::now() as the first view began
	float m_turned = 0; // degrees turned, moving
	u64 m_frame = 0;    // frames moved
	size_t m_next = 0; // the view being held; past the last, done
};
