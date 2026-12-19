// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/arms/effects.h"

#include "src/server/server.h"
#include "src/engine/build/define/content/particles.h"
#include <algorithm>
#include <cmath>

namespace arms {

namespace {
constexpr float HEARD = 128; // m a shot carries: as far as any sound a mod plays (modapi/matter)
ParticleParameters particle(v3f at, v3f vel, float life, float size, const char *texture, u8 glow);
ParticleSpawnerParameters burst(u16 amount, v3f at, float spread, v3f vlo, v3f vhi, float life, float size, const char *texture, u8 glow);
} // namespace

void Effects::muzzle(v3f at, v3f dir)
{
	o.server->spawnParticle("", particle(at, dir * 2, 0.06f, 3.5f, "matter_flame.png", 14));
	o.server->addParticleSpawner(burst(3, at, 0.05f, dir * 0.3f + v3f(-0.1f, 0.2f, -0.1f), dir * 0.8f + v3f(0.1f, 0.5f, 0.1f),
			0.8f, 1.5f, "matter_smoke.png", 0), nullptr, "", "");
}

void Effects::report(const std::string &media, v3f at)
{
	ServerPlayingSound sound;
	sound.spec = SoundSpec(media, 1.0f);
	sound.type = SoundLocation::Position;
	sound.pos = at * BS;
	sound.max_hear_distance = HEARD * BS;
	o.server->playSound(sound, true);
}

void Effects::tracer(v3f from, v3f to)
{
	// a bright mote along most of the way, quick: the eye joins it into a streak
	const v3f way = to - from;
	const float length = way.getLength();
	if (length < 2)
		return;
	constexpr float LIFE = 0.08f;
	o.server->spawnParticle("", particle(from + way * (1 / length), way * (0.9f / LIFE), LIFE, 0.6f, "matter_spark.png", 14));
}

void Effects::impact(v3f at)
{
	o.server->addParticleSpawner(burst(6, at, 0.1f, v3f(-0.8f, 0.4f, -0.8f), v3f(0.8f, 1.6f, 0.8f), 0.3f, 0.7f, "matter_spark.png", 10),
			nullptr, "", "");
	o.server->addParticleSpawner(burst(3, at, 0.1f, v3f(-0.2f, 0.1f, -0.2f), v3f(0.2f, 0.5f, 0.2f), 0.9f, 1.6f, "smoke_puff.png", 0),
			nullptr, "", "");
}

void Effects::blast(v3f at, double kg)
{
	// its fireball and its smoke grow as its charge's cube root, as its reach does
	const float r = (float)std::cbrt(std::max(kg, 0.01)) * 2.5f;
	o.server->addParticleSpawner(burst((u16)std::clamp(r * 12, 8.f, 60.f), at, r * 0.3f, v3f(-r, -r * 0.5f, -r) * 3, v3f(r, r, r) * 3,
			0.25f, r * 3, "matter_flame.png", 14), nullptr, "", "");
	o.server->addParticleSpawner(burst((u16)std::clamp(r * 16, 10.f, 80.f), at, r * 0.5f, v3f(-r, 0.2f, -r), v3f(r, r * 1.5f, r),
			3.f, r * 4, "matter_smoke.png", 0), nullptr, "", "");
	o.server->addParticleSpawner(burst((u16)std::clamp(r * 10, 6.f, 50.f), at, r * 0.4f, v3f(-r, r, -r) * 2, v3f(r, r * 3, r) * 2,
			1.5f, r * 1.2f, "smoke_puff.png", 0), nullptr, "", "");
}

namespace {

ParticleParameters particle(v3f at, v3f vel, float life, float size, const char *texture, u8 glow)
{
	ParticleParameters p;
	p.pos = at * BS;
	p.vel = vel * BS;
	p.expirationtime = life;
	p.size = size;
	p.texture.string = texture;
	p.glow = glow;
	return p;
}

ParticleSpawnerParameters burst(u16 amount, v3f at, float spread, v3f vlo, v3f vhi, float life, float size, const char *texture, u8 glow)
{
	using namespace ParticleParamTypes;
	ParticleSpawnerParameters p;
	p.amount = amount;
	p.time = 0.05f; // (all at once)
	p.pos = v3fRangeTween(v3fRange((at - v3f(spread)) * BS, (at + v3f(spread)) * BS));
	p.vel = v3fRangeTween(v3fRange(vlo * BS, vhi * BS));
	p.exptime = f32RangeTween(f32Range(life * 0.6f, life));
	p.size = f32RangeTween(f32Range(size * 0.6f, size));
	p.texture.string = texture;
	p.texture.alpha = f32Tween(1, 0);
	p.glow = glow;
	return p;
}

} // namespace

} // namespace arms
