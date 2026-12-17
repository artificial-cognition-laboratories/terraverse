// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/effects/src/bake.h"
#include <algorithm>

namespace effects {

namespace {

// Each curve's value at t (0..1): straight between its keys, held past its ends
float sample(const Curve &c, float t);
v3f sample(const Gradient &g, float t);

} // namespace

Def bake(EffectDef def)
{
	auto out = std::make_shared<Baked>();
	for (const EmitterDef &e : def.emitters) {
		BakedEmitter b;
		for (size_t i = 0; i < SAMPLES; i++) {
			const float t = (float)i / (SAMPLES - 1);
			b.grow[i] = sample(e.grow, t);
			b.emission[i] = sample(e.emission, t);
			b.colour[i] = sample(e.colour, t);
		}
		out->emitters.push_back(b);
	}
	for (size_t i = 0; i < SAMPLES; i++)
		out->light[i] = sample(def.light.intensity, (float)i / (SAMPLES - 1));
	out->def = std::move(def);
	return out;
}

namespace {

template <class K, class V>
V between(const std::vector<K> &keys, float t, V K::*value)
{
	if (t <= keys.front().at)
		return keys.front().*value;
	for (size_t i = 1; i < keys.size(); i++)
		if (t <= keys[i].at) {
			const K &a = keys[i - 1], &b = keys[i];
			const float s = b.at > a.at ? (t - a.at) / (b.at - a.at) : 1;
			return a.*value + (b.*value - a.*value) * s;
		}
	return keys.back().*value;
}

float sample(const Curve &c, float t)
{
	return between(c, t, &Key::value);
}

v3f sample(const Gradient &g, float t)
{
	return between(g, t, &ColourKey::rgb);
}

} // namespace

} // namespace effects
