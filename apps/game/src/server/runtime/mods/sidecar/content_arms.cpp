// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/mods/sidecar/content_arms.h"

#include "src/server/runtime/mods/sidecar/content_held.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/mods/sidecar/sidecar.h"
#include <sstream>

namespace sidecar::content {

namespace {
float number(const mp::Value &v, const char *field) { return (float)v.at(field).asNumber(); }
u16 whole(const mp::Value &v, const char *field) { return (u16)v.at(field).asInt(); }
arms::Shot shotOf(const mp::Value &v);
arms::Gun gunOf(const std::string &item, const mp::Value &v);
arms::Spout spoutOf(const mp::Value &v);
void print(std::ostream &os, const arms::Shot &s) { os << s.speed << ' ' << s.mass << ' ' << s.diameter << ' '; }
} // namespace

void armsOf(const mp::Value &v, Content::Item &item)
{
	if (const mp::Value &gun = v.at("gun"); !gun.isNil())
		item.gun = gunOf(item.name, gun);
	if (const mp::Value &g = v.at("grenade"); !g.isNil())
		item.grenade = arms::Grenade{ .fuse = number(g, "fuse"), .thrown = number(g, "throw"), .strikes = g.at("strikes").asBool(), .burst = burstOf(g.at("burst")) };
	if (const mp::Value &d = v.at("detonator"); !d.isNil())
		item.detonator = arms::Detonator{ number(d, "range") };
	if (const mp::Value &s = v.at("spout"); !s.isNil())
		item.spout = spoutOf(s);
	item.moving = movingOf(item.name, v.at("moving"));
}

arms::Burst burstOf(const mp::Value &v)
{
	return {
		.joules = v.at("joules").asNumber(),
		.fragments = whole(v, "fragments"),
		.fragment = shotOf(v.at("fragment")),
		.cone = number(v, "cone"),
		.fire = number(v, "fire"),
		.effect = nameOr(v.at("effect")),
		.sound = nameOr(v.at("sound")),
	};
}

std::string armsPrinted(const Content::Item &i)
{
	std::ostringstream os;
	if (i.gun) {
		const arms::Gun &g = *i.gun;
		os << "gun " << g.round << ' ' << (int)g.action << ' ' << (int)g.loads << ' ' << g.burst << ' ' << g.pellets << ' ' << g.magazine << ' ' << g.sticks << g.recoilless << ' ';
		for (const float f : { g.rate, g.spread, g.reload, g.mass, g.zoom, g.spin, g.draw })
			os << f << ' ';
		for (const auto *name : { &g.muzzle_effect, &g.impact_effect, &g.tracer_effect, &g.sound, &g.reload_sound })
			os << name->value_or("") << ' ';
		print(os, g.shot);
		os << (g.bursts ? burstPrinted(*g.bursts) : "") << '\n';
	}
	for (const moving::Piece &p : i.moving) {
		os << "moving " << (int)p.part << ' ';
		for (const v3f &v : { p.at, p.by, p.about, p.turn })
			os << v.X << ',' << v.Y << ',' << v.Z << ' ';
		os << serialized(p.voxels) << '\n';
	}
	if (i.grenade)
		os << "grenade " << i.grenade->fuse << ' ' << i.grenade->thrown << ' ' << i.grenade->strikes << ' ' << burstPrinted(i.grenade->burst) << '\n';
	if (i.detonator)
		os << "detonator " << i.detonator->range << '\n';
	if (i.spout)
		os << "spout " << i.spout->matter << ' ' << i.spout->kelvin << ' ' << i.spout->rate << ' ' << i.spout->litres << ' '
		   << i.spout->speed << ' ' << i.spout->spread << ' ' << i.spout->tank << ' ' << i.spout->effect.value_or("") << '\n';
	return os.str();
}

std::string burstPrinted(const arms::Burst &b)
{
	std::ostringstream os;
	os << b.joules << ' ' << b.fragments << ' ' << b.cone << ' ' << b.fire << ' ' << b.effect.value_or("") << ' ' << b.sound.value_or("") << ' ';
	print(os, b.fragment);
	return os.str();
}

namespace {

// { speed (m/s), grams, mm }
arms::Shot shotOf(const mp::Value &v)
{
	return { .speed = number(v, "speed"), .mass = number(v, "grams") / 1000, .diameter = number(v, "mm") / 1000 };
}

arms::Gun gunOf(const std::string &item, const mp::Value &v)
{
	const s64 action = v.at("action").asInt();
	if (action < 0 || action >= (s64)arms::Action::Count)
		throw Error(item + ": a gun of action " + std::to_string(action));
	const mp::Value &effects = v.at("effects");
	arms::Gun g;
	g.round = v.at("round").asString();
	g.shot = shotOf(v.at("shot"));
	g.rate = number(v, "rate");
	g.action = (arms::Action)action;
	g.pellets = whole(v, "pellets");
	g.spread = number(v, "spread");
	g.magazine = whole(v, "magazine");
	g.reload = number(v, "reload");
	g.loads = v.at("each").asBool() ? arms::Loads::EACH : arms::Loads::WHOLE;
	g.burst = whole(v, "burst");
	g.mass = number(v, "kg");
	g.zoom = number(v, "zoom");
	g.spin = number(v, "spin");
	g.draw = number(v, "draw");
	g.recoilless = v.at("recoilless").asBool();
	g.sticks = v.at("sticks").asBool();
	if (!v.at("bursts").isNil())
		g.bursts = burstOf(v.at("bursts"));
	g.muzzle_effect = nameOr(effects.at("muzzle"));
	g.impact_effect = nameOr(effects.at("impact"));
	g.tracer_effect = nameOr(effects.at("tracer"));
	g.sound = nameOr(v.at("sound"));
	g.reload_sound = nameOr(v.at("reloadSound"));
	return g;
}

arms::Spout spoutOf(const mp::Value &v)
{
	return { v.at("matter").asString(), (float)v.at("kelvin").asNumber(), (float)v.at("rate").asNumber(), (float)v.at("litres").asNumber(),
		(float)v.at("speed").asNumber(), (float)v.at("spread").asNumber(), (float)v.at("tank").asNumber(), nameOr(v.at("effect")) };
}

} // namespace

} // namespace sidecar::content
