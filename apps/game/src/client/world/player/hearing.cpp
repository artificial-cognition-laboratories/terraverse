// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/hearing.h"
#include <cmath>

namespace {
struct Scene
{
	std::optional<v2f> wind; // m/s east and north
	v3f facing;
	sound::space::Around around;
};
// The bed's scene: the wind's speed and where it comes from about the listener, the leaves and sky round them
sound::bed::Scene bedScene(const Scene &s);
} // namespace

std::unique_ptr<Hearing> Hearing::boot(Opts o)
{
	return std::unique_ptr<Hearing>(new Hearing(audio::Audio::boot({.store = o.store, .hrtf = o.hrtf, .into = o.into}), o.nodes));
}

Hearing::Hearing(std::unique_ptr<audio::Audio> a, const NodeDefManager &nodes) :
	audio(std::move(a)),
	footfalls({/* audio */ *audio, /* nodes */ nodes}),
	handwork({/* audio */ *audio, /* nodes */ nodes}),
	surroundings({/* nodes */ nodes})
{}

void Hearing::update(const Frame &f)
{
	audio->volume(f.volume);
	if (const std::optional<Surroundings::Heard> heard = surroundings.listen(f.map, f.ear, f.dtime)) {
		audio->surroundings(heard->echo);
		m_around = heard->around;
	}
	audio->bed(bedScene({.wind = f.wind, .facing = f.facing, .around = m_around}));
	audio->listen({/* at */ f.ear, /* velocity */ f.velocity, /* facing */ f.facing, /* up */ f.up}, f.dtime);
	if (f.posing)
		footfalls.update(*f.posing, f.map, f.feet, f.under, f.moving, f.dtime);
}

namespace {

sound::bed::Scene bedScene(const Scene &s)
{
	const v2f wind = s.wind.value_or(v2f(0, 0));
	const float speed = wind.getLength();
	// where it comes from (against where it blows), about where they face: positive to their left (x east, z north)
	const v2f from = speed > 0 ? -wind / speed : v2f(0, 1), facing = v2f(s.facing.X, s.facing.Z);
	const float angle = facing.getLengthSQ() > 0 ? std::atan2(facing.X * from.Y - facing.Y * from.X, facing.dotProduct(from)) : 0;
	// TEMP (2026-12-21): sea-level air, as audio.cpp's voices, until sprint 163's step 8 reads the air where they stand
	return {.wind = speed, .from = angle, .leaves = s.around.leaves, .open = s.around.open, .density = 1.225f};
}

} // namespace
