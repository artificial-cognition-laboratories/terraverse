// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/hearing.h"

std::unique_ptr<Hearing> Hearing::boot(Opts o)
{
	return std::unique_ptr<Hearing>(new Hearing(audio::Audio::boot({/* store */ o.store, /* hrtf */ o.hrtf}), o.nodes));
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
	if (const std::optional<sound::space::Echo> echo = surroundings.listen(f.map, f.ear, f.dtime))
		audio->surroundings(*echo);
	audio->listen({/* at */ f.ear, /* velocity */ f.velocity, /* facing */ f.facing, /* up */ f.up}, f.dtime);
	if (f.posing)
		footfalls.update(*f.posing, f.map, f.feet, f.under, f.moving, f.dtime);
}
