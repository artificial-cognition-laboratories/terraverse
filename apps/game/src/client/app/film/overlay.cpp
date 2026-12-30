// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/overlay.h"
#include "src/client/views/game/camera.h"
#include "src/engine/platform/base/constants.h"
#include <ICameraSceneNode.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace film {

namespace {
// The page's mark (interface/src/film/mark.ts): a square in the top left corner, a share of the picture's
// height across, its colour the frame's number four bits a channel.
constexpr float MARK = 1 / 90.f;
u32 across(const Picture &p) { return std::max(4u, (u32)std::ceil(p.size.Height * MARK)); }

struct Seen { float x, y; bool ahead; }; // shares of the picture, from its top left
Seen onScreen(const v3f &at, const Camera &camera);
}

Overlay::Overlay(Opts o) : o(std::move(o)) {}

std::optional<float> Overlay::since(const Over &one, float t) const
{
	float start = one.at;
	if (!one.cue.empty()) {
		const auto cued = m_cues.find(one.cue);
		if (cued == m_cues.end())
			return std::nullopt;
		start += cued->second;
	}
	if (t < start || t >= start + one.seconds)
		return std::nullopt;
	return t - start;
}

bool Overlay::any(float t) const
{
	return std::any_of(o.over.begin(), o.over.end(), [&](const Over &one) { return since(one, t).has_value(); });
}

void Overlay::tell(float t, u32 n, const Camera &camera, bool marking)
{
	Json::Value v;
	v["n"] = n;
	v["marking"] = marking;
	v["over"] = Json::arrayValue;
	for (const Over &one : o.over) {
		const std::optional<float> up = since(one, t);
		if (!up)
			continue;
		Json::Value piece;
		piece["key"] = one.key;
		piece["piece"] = one.piece;
		piece["props"] = one.props;
		piece["t"] = *up;
		piece["seconds"] = one.seconds;
		if (one.pinned) {
			const std::optional<v3f> from = one.pin_body ? o.body(one.pin_body) : v3f(0);
			if (!from)
				continue; // (what it was on is gone)
			const Seen seen = onScreen(*from + one.pin, camera);
			piece["pin"]["x"] = seen.x;
			piece["pin"]["y"] = seen.y;
			piece["pin"]["seen"] = seen.ahead && o.clear(*from + one.pin);
		}
		v["over"].append(piece);
	}
	o.page(v);
}

bool Overlay::marked(const Picture &shown, u32 n)
{
	const u32 mid = across(shown) / 2;
	const u8 *c = shown.at(mid, mid);
	for (int i = 0; i < 3; i++)
		if (std::abs((int)c[i] - (int)(((n >> (4 * i)) & 15) * 17)) > 6)
			return false;
	return true;
}

void Overlay::unmark(Picture &shown, const Picture &under)
{
	// under the mark is the picture, unless the page has something there: then what's beside it, carried across
	const u32 size = std::min(across(shown) + 1, shown.size.Width - 1);
	for (u32 y = 0; y < std::min(size, shown.size.Height); y++) {
		const u8 *beside = shown.at(size, y), *was = under.at(size, y);
		const bool bare = std::equal(beside, beside + 3, was, [](u8 a, u8 b) { return std::abs((int)a - (int)b) <= 2; });
		for (u32 x = 0; x < size; x++)
			std::copy_n(bare ? under.at(x, y) : beside, 3, shown.at(x, y));
	}
}

namespace {

Seen onScreen(const v3f &at, const Camera &camera)
{
	scene::ICameraSceneNode *node = camera.getCameraNode();
	const v3f p = at * BS - intToFloat(camera.getOffset(), BS);
	core::matrix4 m = node->getProjectionMatrix();
	m *= node->getViewMatrix();
	const float *e = m.pointer();
	const float w = p.X * e[3] + p.Y * e[7] + p.Z * e[11] + e[15];
	if (w <= 0.01f)
		return { 0.5f, 0.5f, false };
	const float x = (p.X * e[0] + p.Y * e[4] + p.Z * e[8] + e[12]) / w;
	const float y = (p.X * e[1] + p.Y * e[5] + p.Z * e[9] + e[13]) / w;
	return { (x + 1) / 2, (1 - y) / 2, true };
}

} // namespace

} // namespace film
