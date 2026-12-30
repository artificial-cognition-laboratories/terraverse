// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// The specific force and turn an IMU in the head would read, in the head's axes.
#include "src/client/app/headless/senses/sense.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/body.h"
#include "src/client/world/session/client.h"
#include "src/engine/platform/base/constants.h"

namespace headless::senses {

namespace {

// The head's axes in the world place, looking `yaw` (+ left of north) and `pitch` (+ down), degrees.
struct Axes
{
	v3f forward, left, up;
	Axes(float yaw, float pitch)
	{
		const float y = yaw * RAD, p = pitch * RAD;
		// yaw 0 looks north; + turns it west (left)
		forward = v3f(-std::sin(y) * std::cos(p), std::cos(y) * std::cos(p), -std::sin(p));
		left = v3f(-std::cos(y), -std::sin(y), 0);
		up = forward.crossProduct(left);
	}
	v3f in(v3f world) const { return v3f(world.dotProduct(forward), world.dotProduct(left), world.dotProduct(up)); }
};

class Imu : public Sense
{
public:
	void step(const Moment &now) override
	{
		const v3f speed = place::said(now.player.getSpeed() / BS);
		if (now.dtime > 0) {
			// at the first step it's as if it had always been so: at rest
			m_accel = m_moved ? (speed - m_speed) / now.dtime : v3f(0);
			m_turned = m_moved ? v3f((now.yaw - m_yaw) * RAD / now.dtime, (now.pitch - m_pitch) * RAD / now.dtime, 0) : v3f(0);
		}
		m_speed = speed;
		m_yaw = now.yaw;
		m_pitch = now.pitch;
		m_moved = true;
	}
	std::vector<Json::Value> read(const Moment &now) override
	{
		const v3f foot = now.player.getPosition() / BS;
		// the world's pull, in the place's axes (a field on a planet); none till its bodies are known
		const std::optional<v3f> pull = now.client.getBody().gravityAt(v3d(foot.X, foot.Y, foot.Z));
		if (!pull)
			return {};
		const Axes axes(now.yaw, now.pitch);
		// what an accelerometer reads: the acceleration less gravity's pull (so at rest, 1 g up)
		const v3f f = axes.in(m_accel - place::said(*pull));
		const v3f w = axes.in(v3f(0, 0, m_turned.X) + axes.left * m_turned.Y);
		return { vector({ f.X, f.Y, f.Z, w.X, w.Y, w.Z }) };
	}

private:
	v3f m_speed, m_accel, m_turned; // the world place's axes, m; and yaw, pitch rad/s
	float m_yaw = 0, m_pitch = 0;
	bool m_moved = false;
};

} // namespace

std::unique_ptr<Sense> imu() { return std::make_unique<Imu>(); }

} // namespace headless::senses
