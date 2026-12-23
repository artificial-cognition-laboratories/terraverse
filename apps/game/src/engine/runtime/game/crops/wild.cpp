// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/game/crops/crops.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

// Where plants grow wild (sprint 193): each plant's niche against a place, in integers, so every machine lays the
// same plants
namespace crops {

namespace {

using terragen::fix;
using terragen::ONE;

// light at or over this is open ground; under it, shade
const fix OPEN_FROM = ONE * 6 / 10;
// a drift's size: the patch noise's cell, in blocks
const s32 DRIFT = 24;
// a sward's community (which grasses lead here) and its clumps (each spreading by its roots), in blocks
const s32 COMMUNITY = 64, CLUMP = 6;
// a stand's noise, in blocks: its patches a few blocks across
const s32 STAND = 9;
// a niche's edges fade over this much of heat or wet, so no line's drawn across the land
const fix EDGE = ONE / 10;

fix toFix(double v) { return (fix)std::lround(v * ONE); }
// 0 outside [lo, hi], 1 inside it by EDGE, a ramp between
fix within(fix v, const fix range[2]);
// Value noise, 0..ONE, smooth over DRIFT blocks: each plant's own field of drifts

} // namespace

Niche nicheOf(const Json::Value &v, const std::string &plant)
{
	Niche n;
	if (v.isNull())
		return n;
	if (v.isNumeric()) {
		if (v.asDouble() < 0)
			throw std::invalid_argument(plant + ": wild is a weight, 0 or more, or its niche");
		n.weight = (u32)std::lround(v.asDouble() * 100);
		return n;
	}
	if (!v.isObject())
		throw std::invalid_argument(plant + ": wild is a weight or a niche ({weight, heat, wet, light, bank, patch})");
	for (const std::string &key : v.getMemberNames())
		if (key != "weight" && key != "heat" && key != "wet" && key != "light" && key != "bank" && key != "patch" && key != "stand")
			throw std::invalid_argument(plant + ": wild has no " + key + " (weight, heat, wet, light, bank, patch, stand)");
	const auto range = [&](const char *key, fix out[2]) {
		if (!v.isMember(key))
			return;
		const Json::Value &r = v[key];
		if (!r.isArray() || r.size() != 2 || r[0].asDouble() > r[1].asDouble())
			throw std::invalid_argument(plant + ": wild's " + key + " is [low, high], each −1..1");
		out[0] = toFix(r[0].asDouble());
		out[1] = toFix(r[1].asDouble());
	};
	range("heat", n.heat);
	range("wet", n.wet);
	const double weight = v.get("weight", 1).asDouble(), patch = v.get("patch", 0).asDouble();
	if (weight < 0 || patch < 0 || patch >= 1)
		throw std::invalid_argument(plant + ": wild's weight is 0 or more, its patch 0..1 (short of 1)");
	n.weight = (u32)std::lround(weight * 100);
	n.patch = toFix(patch);
	const double stand = v.get("stand", 0).asDouble();
	if (stand < 0 || stand >= 1)
		throw std::invalid_argument(plant + ": wild's stand is 0..1 (short of 1): the share of its place it stands in");
	n.stand = toFix(stand);
	const std::string light = v.get("light", "any").asString();
	if (light == "open")
		n.light = Niche::Light::Open;
	else if (light == "shade")
		n.light = Niche::Light::Shade;
	else if (light != "any")
		throw std::invalid_argument(plant + ": wild's light is open, shade or any");
	n.bank = v.get("bank", false).asBool();
	return n;
}

Crops::Here Crops::wildHere(const Place &p, Layer layer) const
{
	Here here;
	u32 sum = 0;
	for (size_t i = 0; i < m_plants.size(); i++) {
		const Niche &n = m_plants[i].wild;
		if ((m_plants[i].family >= 0) != (layer == Layer::Swards))
			continue;
		if (n.weight == 0 || (n.bank && !p.bank))
			continue;
		if ((n.light == Niche::Light::Open && p.light < OPEN_FROM) || (n.light == Niche::Light::Shade && p.light >= OPEN_FROM))
			continue;
		s64 w = (s64)n.weight * within(p.heat, n.heat) / ONE * within(p.wet, n.wet) / ONE;
		if (n.patch > 0) {
			const fix d = drift(p.x, p.z, p.seed ^ (u32)(i + 1) * 0x9E3779B9u, DRIFT);
			w = d <= n.patch ? 0 : w * (d - n.patch) / (ONE - n.patch) * 2;
		}
		// a grass leads where its community does, and stands in clumps within it (every stature of it alike)
		if (m_plants[i].family >= 0) {
			const u32 f = p.seed ^ (u32)(m_plants[i].family + 1) * 0x85EBCA77u;
			const s64 community = drift(p.x, p.z, f, COMMUNITY), clump = drift(p.x, p.z, f ^ 0xC2B2AE3Du, CLUMP);
			w = w * (ONE / 8 + community * 2) / ONE * (ONE / 4 + clump * 3 / 2) / ONE;
		}
		if (w <= 0)
			continue;
		sum += (u32)w;
		here.emplace_back(sum, (u8)(i + 1));
	}
	return here;
}

std::optional<u8> Crops::standHere(const Place &p) const
{
	for (size_t i = 0; i < m_plants.size(); i++) {
		const Niche &n = m_plants[i].wild;
		if (n.stand == 0 || (n.bank && !p.bank))
			continue;
		if ((n.light == Niche::Light::Open && p.light < OPEN_FROM) || (n.light == Niche::Light::Shade && p.light >= OPEN_FROM))
			continue;
		// (well inside its climate: a stand's where it thrives)
		if (within(p.heat, n.heat) < ONE || within(p.wet, n.wet) < ONE)
			continue;
		if (drift(p.x, p.z, p.seed ^ (u32)(i + 1) * 0x27D4EB2Fu, STAND) > ONE - n.stand)
			return (u8)(i + 1);
	}
	return std::nullopt;
}

std::optional<u8> Crops::sibling(u8 plant, int stature) const
{
	const Plant *p = of(plot::Spot{ plant, 0 });
	if (!p || p->family < 0 || stature < 0 || stature > 2)
		return std::nullopt;
	const u8 s = m_statures[p->family][stature];
	return s ? std::optional<u8>(s) : std::nullopt;
}

std::optional<u8> Crops::pick(const Here &here, u32 roll)
{
	if (here.empty())
		return std::nullopt;
	const u32 at = roll % here.back().first;
	for (const auto &[upto, plant] : here)
		if (at < upto)
			return plant;
	return here.back().second;
}

namespace {

fix within(fix v, const fix range[2])
{
	if (v < range[0] - EDGE / 2 || v > range[1] + EDGE / 2)
		return 0;
	const fix in = std::min(v - (range[0] - EDGE / 2), (range[1] + EDGE / 2) - v);
	return std::clamp<fix>((fix)((s64)in * ONE / EDGE), 0, ONE);
}

u32 hashed(s32 x, s32 z, u32 seed)
{
	u32 h = (u32)x * 0x8DA6B343u ^ (u32)z * 0xD8163841u ^ seed * 0xCB1AB31Fu;
	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	return h ^ (h >> 15);
}

} // namespace

fix drift(s32 x, s32 z, u32 seed, s32 scale)
{
	const auto cell = [scale](s32 v) { return v >= 0 ? v / scale : -((-v + scale - 1) / scale); };
	const s32 cx = cell(x), cz = cell(z);
	const s64 fx = (s64)(x - cx * scale) * ONE / scale, fz = (s64)(z - cz * scale) * ONE / scale;
	const auto corner = [&](s32 dx, s32 dz) { return (s64)(hashed(cx + dx, cz + dz, seed) >> 16); };
	// (smoothstep, so drifts have no corners)
	const s64 sx = fx * fx / ONE * (3 * ONE - 2 * fx) / ONE, sz = fz * fz / ONE * (3 * ONE - 2 * fz) / ONE;
	const s64 a = corner(0, 0) + (corner(1, 0) - corner(0, 0)) * sx / ONE;
	const s64 b = corner(0, 1) + (corner(1, 1) - corner(0, 1)) * sx / ONE;
	return (fix)(a + (b - a) * sz / ONE);
}

} // namespace crops
