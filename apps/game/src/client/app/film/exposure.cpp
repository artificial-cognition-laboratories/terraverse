// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/exposure.h"
#include "src/engine/platform/base/exceptions.h"
#include <IImage.h>
#include <IVideoDriver.h>
#include <array>
#include <cmath>
#include <utility>

namespace film {

namespace {
constexpr size_t FINE = 4096; // steps of light, back to a screen's 256

const std::array<float, 256> &toLight()
{
	static const std::array<float, 256> table = [] {
		std::array<float, 256> t;
		for (int i = 0; i < 256; i++) {
			const float s = i / 255.f;
			t[i] = s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
		}
		return t;
	}();
	return table;
}

// (by the root of the light, so the dark's as finely kept as the bright)
const std::array<u8, FINE + 1> &toScreen()
{
	static const std::array<u8, FINE + 1> table = [] {
		std::array<u8, FINE + 1> t;
		for (size_t i = 0; i <= FINE; i++) {
			const float root = i / (float)FINE, l = root * root;
			const float s = l <= 0.0031308f ? l * 12.92f : 1.055f * std::pow(l, 1 / 2.4f) - 0.055f;
			t[i] = (u8)std::lround(std::min(1.f, s) * 255);
		}
		return t;
	}();
	return table;
}
} // namespace

Picture readBack(video::IVideoDriver *driver)
{
	video::IImage *shot = driver->createScreenShot();
	if (!shot)
		throw BaseException("film: the frame couldn't be read back from the graphics card");
	Picture p;
	p.size = shot->getDimension();
	p.rgb.resize(3 * (size_t)p.size.Width * p.size.Height);
	// (A8R8G8B8: a u32 a pixel, as the driver hands every screenshot)
	const bool plain = shot->getColorFormat() == video::ECF_A8R8G8B8;
	for (u32 y = 0; y < p.size.Height; y++) {
		u8 *to = p.at(0, y);
		const u32 *from = reinterpret_cast<const u32 *>(static_cast<const u8 *>(shot->getData()) + (size_t)y * shot->getPitch());
		for (u32 x = 0; x < p.size.Width; x++, to += 3) {
			const u32 c = plain ? from[x] : shot->getPixel(x, y).color;
			to[0] = c >> 16;
			to[1] = c >> 8;
			to[2] = c;
		}
	}
	shot->drop();
	return p;
}

void Exposure::add(Picture picture)
{
	const std::array<float, 256> &light = toLight();
	if (m_count == 0) {
		m_only = std::move(picture);
		m_count = 1;
		return;
	}
	if (picture.rgb.size() != m_only.rgb.size())
		throw BaseException("film: the window changed size in the middle of a frame");
	if (m_count == 1) {
		m_sum.resize(m_only.rgb.size());
		for (size_t i = 0; i < m_sum.size(); i++)
			m_sum[i] = light[m_only.rgb[i]];
	}
	for (size_t i = 0; i < m_sum.size(); i++)
		m_sum[i] += light[picture.rgb[i]];
	m_count++;
}

Picture Exposure::develop()
{
	if (m_count > 1) {
		const std::array<u8, FINE + 1> &screen = toScreen();
		for (size_t i = 0; i < m_sum.size(); i++)
			m_only.rgb[i] = screen[(size_t)(std::sqrt(m_sum[i] / m_count) * FINE + 0.5f)];
	}
	m_count = 0;
	return std::exchange(m_only, {});
}

} // namespace film
