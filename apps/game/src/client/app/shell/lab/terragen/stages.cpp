// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/terragen/stages.h"
#include "library/platform/error/error.h"
#include "src/client/app/shell/errors.gen.h"
#include "src/engine/platform/util/text/base64.h"
#include <algorithm>
#include <cmath>

namespace lab {

namespace {

using namespace terragen;

// shaded as a map is: lit from the north-west, slopes drawn this many times as steep (a cell's tens of blocks
// across, its rise a few: unexaggerated, a range is barely shaded)
constexpr double STEEPER = 6;
// a height's colour: the sea blue by its depth, the land a hypsometric ramp to `top`
void colourOf(double blocks, double top, uint8_t out[3]);

} // namespace

Json::Value Stages::names(const WorldCode &code)
{
	std::lock_guard hold(m_lock);
	Json::Value out(Json::arrayValue);
	for (const GridStage &s : made(code))
		out.append(s.name);
	return out;
}

Json::Value Stages::map(const WorldCode &code, int index, int width)
{
	std::lock_guard hold(m_lock);
	const std::vector<GridStage> &stages = made(code);
	if (index < 0 || index >= (int)stages.size())
		err::fail(shell::errors::BadIntent, { .detail = "lab.stage: no stage " + std::to_string(index) });
	const int w = std::clamp(width, 64, 2048), h = w / 2;
	const std::vector<fix> &height = stages[index].height;
	const Sphere &sphere = gridSphere();
	const double scale = (double)heightScale(code) / ONE; // blocks a unit
	// each pixel's height (the cell it's in), then its colour shaded by the slope across its neighbours
	std::vector<double> blocks((size_t)w * h);
	for (int j = 0; j < h; j++)
		for (int i = 0; i < w; i++) {
			const double lat = M_PI / 2 - M_PI * (j + 0.5) / h, lon = 2 * M_PI * (i + 0.5) / w - M_PI;
			const auto f = [](double v) { return (fix)std::llround(v * ONE); };
			const Dir d{ f(std::cos(lat) * std::cos(lon)), f(std::sin(lat)), f(std::cos(lat) * std::sin(lon)) };
			blocks[(size_t)j * w + i] = (double)height[sphere.cell(d)] / ONE * scale;
		}
	const double across = code.size / (double)w; // blocks a pixel, at the equator
	std::string rgba((size_t)w * h * 4, '\0');
	for (int j = 0; j < h; j++) {
		const double squeeze = std::max(0.05, std::cos(M_PI / 2 - M_PI * (j + 0.5) / h)); // (a pixel's narrower toward the poles)
		for (int i = 0; i < w; i++) {
			const double here = blocks[(size_t)j * w + i];
			const double east = blocks[(size_t)j * w + (i + 1) % w], south = blocks[(size_t)std::min(h - 1, j + 1) * w + i];
			const double dx = (east - here) / (across * squeeze) * STEEPER, dy = (south - here) / across * STEEPER;
			// (light from the north-west: up the slope toward it, brighter)
			const double shade = std::clamp(1.0 + (-dx * 0.7 + dy * 0.7) * 4, 0.45, 1.35);
			uint8_t c[3];
			colourOf(here, m_top, c);
			char *p = &rgba[((size_t)j * w + i) * 4];
			for (int k = 0; k < 3; k++)
				p[k] = (char)(uint8_t)std::clamp(c[k] * (here >= 0 ? shade : 1.0), 0.0, 255.0);
			p[3] = (char)255;
		}
	}
	Json::Value out;
	out["width"] = w;
	out["height"] = h;
	out["top"] = m_top;
	out["rgba"] = base64_encode(rgba);
	return out;
}

const std::vector<GridStage> &Stages::made(const WorldCode &code)
{
	if (code.key() != m_for) {
		m_stages = gridStages(code);
		m_for = code.key();
		m_top = 1;
		const double scale = (double)heightScale(code) / ONE;
		for (const GridStage &s : m_stages)
			for (const fix v : s.height)
				m_top = std::max(m_top, (double)v / ONE * scale);
	}
	return m_stages;
}

namespace {

void colourOf(double blocks, double top, uint8_t out[3])
{
	struct Stop { double t; double r, g, b; };
	static constexpr Stop LAND[] = { { 0, 40, 105, 60 }, { 0.2, 140, 158, 82 }, { 0.45, 200, 170, 108 }, { 0.7, 140, 98, 66 }, { 1, 245, 245, 248 } };
	if (blocks < 0) {
		const double t = std::clamp(-blocks / std::max(top, 1.0), 0.0, 1.0);
		out[0] = (uint8_t)(50 - 35 * t);
		out[1] = (uint8_t)(115 - 70 * t);
		out[2] = (uint8_t)(180 - 90 * t);
		return;
	}
	const double t = std::clamp(blocks / std::max(top, 1.0), 0.0, 1.0);
	for (size_t k = 1; k < std::size(LAND); k++)
		if (t <= LAND[k].t) {
			const Stop &a = LAND[k - 1], &b = LAND[k];
			const double f = (t - a.t) / (b.t - a.t);
			out[0] = (uint8_t)(a.r + (b.r - a.r) * f);
			out[1] = (uint8_t)(a.g + (b.g - a.g) * f);
			out[2] = (uint8_t)(a.b + (b.b - a.b) * f);
			return;
		}
	out[0] = out[1] = out[2] = 245;
}

} // namespace

} // namespace lab
