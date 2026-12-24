// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/magic/magic.h"

#include "src/engine/runtime/game/people.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/game/arms/muzzle.h"
#include "src/engine/runtime/game/effects/played.h"
#include "src/engine/runtime/game/magic/reach.h"
#include "src/engine/runtime/state/world/objects/player_sao.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/runtime/state/objects/remoteplayer.h"
#include "src/engine/platform/system/log.h"
#include <cmath>

namespace magic {

namespace {
constexpr float HAND = 0.6f;  // nodes before the eye a bolt leaves from
constexpr float TOLD = 0.1f;  // s between telling clients where a homing bolt is
constexpr float SLACK = 0.9f; // of a cooldown the server holds to: a client's clock runs a little apart
constexpr float FALLING = 40; // m/s a fall comes down at, at least
constexpr float LINE_DEPTH = 4; // m below its place a line's nova finds the ground
constexpr float HEARD = 128; // m a spell carries: as far as a shot (arms/effects.cpp)
std::optional<v3f> aimOf(const Json::Value &payload);
std::string json(const Json::Value &v);
// A unit square to `v`: which way a storm's falls are spread
v3f across(v3f v);
} // namespace

std::unique_ptr<Magic> Magic::boot(Opts o)
{
	for (const auto &[item, s] : o.spells)
		for (const std::string *e : { &s.effect, s.impact ? &*s.impact : nullptr })
			if (e && !o.played.has(*e))
				throw BaseException("TypeScript mods: " + item + "'s spell plays " + *e + ", which no mod declared (content.effects)");
	return std::unique_ptr<Magic>(new Magic(std::move(o)));
}

bool Magic::answer(PlayerSAO &who, const std::string &name, const Json::Value &payload)
{
	if (name != "magic.cast")
		return false;
	if (const std::optional<v3f> aim = aimOf(payload))
		cast(who, *aim, muzzle::of(who.getEyePosition() / BS, payload));
	else
		warningstream << "magic: " << who.getPlayer()->getName() << " cast along something that isn't a direction" << std::endl;
	return true;
}

void Magic::cast(PlayerSAO &who, v3f aim, std::optional<v3f> from)
{
	ItemStack selected;
	const auto spell = o.spells.find(who.getWieldedItem(&selected).name);
	if (spell == o.spells.end())
		return; // (it left their hand on the way)
	const Spell &s = spell->second;
	const std::string name = who.getPlayer()->getName();
	const auto now = std::chrono::steady_clock::now();
	auto &ready = m_ready[name][spell->first];
	if (now < ready)
		return;
	if (const auto locks = m_locked.find(name); locks != m_locked.end())
		if (const auto why = locks->second.find(spell->first); why != locks->second.end()) {
			if (o.heard.refused)
				o.heard.refused(name, why->second);
			return;
		}
	ready = now + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<float>(s.cooldown * SLACK));
	fire(s, who.getBasePosition() / BS, who.getEyePosition() / BS, aim, who.getId(), from);
	if (o.heard.cast)
		o.heard.cast(name, spell->first);
}

bool Magic::lock(const std::string &player, const std::string &item, const std::string &reason)
{
	if (!o.spells.count(item))
		return false;
	if (reason.empty())
		m_locked[player].erase(item);
	else
		m_locked[player][item] = reason;
	return true;
}

bool Magic::cast(const std::string &item, v3f feet, v3f eye, v3f aim)
{
	const auto spell = o.spells.find(item);
	if (spell == o.spells.end())
		return false;
	fire(spell->second, feet, eye, v3f(aim).normalize(), 0);
	return true;
}

void Magic::fire(const Spell &s, v3f feet, v3f eye, v3f aim, u16 me, std::optional<v3f> from)
{
	v3f level(aim.X, 0, aim.Z);
	level = level.getLengthSQ() > 0 ? level.normalize() : v3f(1, 0, 0);
	if (s.sound)
		o.world.people.sound({ .media = *s.sound, .at = eye, .hear = HEARD });
	switch (s.kind) {
	case Kind::Nova:
		o.played.play({ .name = s.effect, .at = feet });
		land(s, feet, v3f(0, 1, 0), me);
		break;
	case Kind::Slam: {
		const v3f at = feet + level * (s.reach * 0.5f);
		o.played.play({ .name = s.effect, .at = at, .dir = level });
		land(s, at, level, me);
		break;
	}
	case Kind::Bolt:
		// `count` of them fanned evenly over `fan` degrees about the aim, turned round the up axis
		for (int k = 0; k < s.count; k++) {
			const float turn = s.count > 1 ? (k / float(s.count - 1) - 0.5f) * s.fan * core::DEGTORAD : 0;
			const float c = std::cos(turn), sn = std::sin(turn);
			const v3f dir(aim.X * c - aim.Z * sn, aim.Y, aim.X * sn + aim.Z * c);
			loose(s, from.value_or(eye + aim * HAND), dir, me);
		}
		break;
	case Kind::Chain:
		chain(s, from.value_or(eye + aim * HAND), aim, me);
		break;
	case Kind::Line:
		// each nova a reach further on, on the ground there, one each `every`
		for (int k = 1; k <= s.count; k++)
			m_later.push_back({ m_now + s.every * (k - 1), &s, feet + level * (s.reach * 1.2f * k), level, me, Later::What::Line });
		break;
	case Kind::Fall:
	case Kind::Storm: {
		const v3f target = reach::aimed(o.world, eye, aim, s.range, me);
		const v3f side = across(level), ahead = side.crossProduct(v3f(0, 1, 0));
		const int n = s.kind == Kind::Fall ? 1 : s.count;
		for (int k = 0; k < n; k++) {
			// (spread evenly over a disc, by the golden angle, so a storm covers it without clumping)
			const float r = s.spread * std::sqrt((k + 0.5f) / n), a = k * 2.39996f;
			const v3f at = target + side * (r * std::cos(a)) + ahead * (r * std::sin(a));
			m_later.push_back({ m_now + s.every * k, &s, at, v3f(0, -1, 0), me, Later::What::Fall });
		}
		break;
	}
	}
}

void Magic::loose(const Spell &s, v3f from, v3f dir, u16 caster)
{
	const float speed = std::max(s.speed, s.kind == Kind::Bolt ? 0.f : FALLING);
	m_bolts.push_back({ &s, from, dir, 0, caster, speed, o.played.play({ .name = s.effect, .at = from, .dir = dir, .velocity = dir * speed }) });
}

void Magic::chain(const Spell &s, v3f from, v3f aim, u16 caster)
{
	std::vector<u16> hit;
	std::optional<reach::Body> next = reach::nearest(o.world, from, s.range, caster, hit, aim);
	if (!next) {
		// nothing to strike: it arcs to where they aimed, and grounds there
		const v3f to = reach::aimed(o.world, from, aim, s.range, caster);
		arc(s, from, to);
		land(s, to, aim, caster);
		return;
	}
	for (int k = 0; k <= s.count && next; k++) {
		arc(s, from, next->at);
		hit.push_back(next->id);
		land(s, next->at, (next->at - from).normalize(), caster);
		from = next->at;
		next = reach::nearest(o.world, from, s.reach, caster, hit);
	}
}

void Magic::arc(const Spell &s, v3f from, v3f to)
{
	const v3f way = to - from;
	o.played.play({ .name = s.effect, .at = from, .dir = way, .length = way.getLength() });
	if (s.impact)
		o.played.play({ .name = *s.impact, .at = to, .dir = way });
}

void Magic::step(float dtime)
{
	m_now += dtime;
	// what was put off till now (a line's novas, a storm's falls)
	for (size_t i = 0; i < m_later.size();) {
		if (m_later[i].when > m_now) {
			i++;
			continue;
		}
		const Later l = m_later[i];
		m_later.erase(m_later.begin() + i);
		if (l.what == Later::What::Fall) {
			loose(*l.spell, l.at + v3f(0, l.spell->height, 0), l.dir, l.caster);
		} else if (const std::optional<v3f> on = reach::ground(o.world, l.at, LINE_DEPTH)) {
			o.played.play({ .name = l.spell->effect, .at = *on }); // (up out of the ground)
			land(*l.spell, *on, l.dir, l.caster);
		}
	}
	ServerEnvironment &env = (*o.world.env);
	for (size_t i = 0; i < m_bolts.size();) {
		Bolt &b = m_bolts[i];
		const float go = b.speed * dtime;
		steer(b, dtime);
		std::optional<reach::Struck> hit = reach::struck(env, o.world.nodes.get(), b.at, b.at + b.dir * go, b.caster, b.past);
		// a piercing bolt strikes each body it passes and flies on, till it's passed as many as it pierces
		while (hit && hit->body && (int)b.past.size() < b.spell->pierce) {
			b.past.push_back(hit->body);
			if (b.spell->impact)
				o.played.play({ .name = *b.spell->impact, .at = hit->at, .dir = b.dir });
			land(*b.spell, hit->at, b.dir, b.caster);
			hit = reach::struck(env, o.world.nodes.get(), hit->at, b.at + b.dir * go, b.caster, b.past);
		}
		b.at = hit ? hit->at : b.at + b.dir * go;
		b.flown += go;
		// (a bolt flies straight: each client carries it on from its play, so it isn't told each step where it is.
		// Told every step, a few in flight made a reliable packet each tick each player, and casts backed up)
		const float most = b.spell->kind == Kind::Bolt ? b.spell->range : b.spell->height * 2;
		if (!hit && b.flown < most) {
			i++;
			continue;
		}
		o.played.stop(b.effect);
		if (b.spell->impact)
			o.played.play({ .name = *b.spell->impact, .at = b.at, .dir = b.dir });
		land(*b.spell, b.at, b.dir, b.caster);
		m_bolts.erase(m_bolts.begin() + i);
	}
}

void Magic::steer(Bolt &b, float dtime)
{
	if (b.spell->homing <= 0)
		return;
	// the nearest body ahead of it (within ~20° of its way), turned toward at its rate
	const std::optional<reach::Body> to = reach::nearest(o.world, b.at, b.spell->range * 0.5f, b.caster, b.past, b.dir);
	if (to) {
		const v3f want = (to->at - b.at).normalize();
		const float most = b.spell->homing * core::DEGTORAD * dtime;
		const float angle = std::acos(std::clamp(b.dir.dotProduct(want), -1.f, 1.f));
		const float t = angle <= most ? 1.f : most / angle;
		b.dir = (b.dir * (1 - t) + want * t).normalize();
	}
	// its clients carry it on in a straight line: told where it is and where it's going now and then
	b.told += dtime;
	if (b.told >= TOLD) {
		b.told = 0;
		o.played.move(b.effect, b.at, b.dir, b.dir * b.speed);
	}
}

void Magic::land(const Spell &s, v3f at, v3f dir, u16 caster)
{
	const reach::Area area{ .at = at, .dir = dir, .radius = s.kind == Kind::Chain ? 1.f : s.reach, .half = s.kind == Kind::Slam };
	if (s.hit)
		o.world.people.sound({ .media = *s.hit, .at = at, .hear = HEARD });
	if (s.temperature)
		reach::temper(o.world, area, *s.temperature);
	reach::bodies(o.world, area, caster, { .harm = s.harm, .push = s.push, .element = s.element });
}

bool Magic::strike(const std::string &item, v3f at, v3f dir)
{
	const auto spell = o.spells.find(item);
	if (spell == o.spells.end())
		return false;
	o.played.play({ .name = spell->second.impact.value_or(spell->second.effect), .at = at, .dir = dir });
	land(spell->second, at, dir, 0);
	return true;
}

void Magic::tell(RemotePlayer *player) const
{
	Json::Value v(Json::objectValue);
	for (const auto &[item, s] : o.spells)
		v[item]["cooldown"] = s.cooldown;
	o.world.people.ui(player, "magic", json(v));
}

namespace {

std::optional<v3f> aimOf(const Json::Value &payload)
{
	const Json::Value &a = payload["aim"];
	if (!a.isArray() || a.size() != 3 || !a[0].isNumeric() || !a[1].isNumeric() || !a[2].isNumeric())
		return std::nullopt;
	const v3f aim(a[0].asFloat(), a[1].asFloat(), a[2].asFloat());
	if (!std::isfinite(aim.X) || !std::isfinite(aim.Y) || !std::isfinite(aim.Z) || aim.getLengthSQ() < 0.5f || aim.getLengthSQ() > 2)
		return std::nullopt;
	return v3f(aim).normalize();
}

std::string json(const Json::Value &v)
{
	Json::StreamWriterBuilder w;
	w["indentation"] = "";
	return Json::writeString(w, v);
}

v3f across(v3f v)
{
	return v.crossProduct(v3f(0, 1, 0)).normalize();
}

} // namespace

} // namespace magic
