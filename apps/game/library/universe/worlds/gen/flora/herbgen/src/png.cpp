// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/worlds/gen/flora/herbgen/herbgen.h"
#include <algorithm>

// A PNG of an image's RGBA rows (as look's: TEMP(2026-12-22) twice, till a PNG writer has its own library in platform/), its deflate stored uncompressed: a few kilobytes a texture, and no library
namespace herbgen {

namespace {

uint32_t crc(const uint8_t *p, size_t n);
void be(std::string &out, uint32_t v);

} // namespace

std::string png(const Image &tile)
{
	const int w = tile.width, h = tile.height;
	std::vector<uint8_t> raw;
	for (int y = 0; y < h; y++) {
		raw.push_back(0); // no filter
		raw.insert(raw.end(), tile.rgba.begin() + (size_t)y * w * 4, tile.rgba.begin() + (size_t)(y + 1) * w * 4);
	}
	std::vector<uint8_t> z{ 0x78, 0x01 };
	uint32_t a = 1, b = 0;
	for (const uint8_t v : raw) {
		a = (a + v) % 65521;
		b = (b + a) % 65521;
	}
	for (size_t at = 0; at < raw.size(); at += 65535) {
		const size_t len = std::min<size_t>(65535, raw.size() - at);
		z.insert(z.end(), { (uint8_t)(at + len == raw.size()), (uint8_t)(len & 255), (uint8_t)(len >> 8),
				(uint8_t)(~len & 255), (uint8_t)((~len >> 8) & 255) });
		z.insert(z.end(), raw.begin() + (long)at, raw.begin() + (long)(at + len));
	}
	for (int s = 24; s >= 0; s -= 8)
		z.push_back((b << 16 | a) >> s & 255);

	std::string out("\x89PNG\r\n\x1a\n", 8);
	const auto chunk = [&](const char *type, const std::vector<uint8_t> &data) {
		be(out, (uint32_t)data.size());
		std::vector<uint8_t> td(type, type + 4);
		td.insert(td.end(), data.begin(), data.end());
		out.append((const char *)td.data(), td.size());
		be(out, crc(td.data(), td.size()) ^ 0xffffffffu);
	};
	std::vector<uint8_t> ihdr;
	for (const uint32_t v : { (uint32_t)w, (uint32_t)h })
		for (int s = 24; s >= 0; s -= 8)
			ihdr.push_back(v >> s & 255);
	ihdr.insert(ihdr.end(), { 8, 6, 0, 0, 0 }); // 8 bits, RGBA
	chunk("IHDR", ihdr);
	chunk("IDAT", z);
	chunk("IEND", {});
	return out;
}

namespace {

uint32_t crc(const uint8_t *p, size_t n)
{
	uint32_t c = 0xffffffffu;
	for (size_t i = 0; i < n; i++) {
		c ^= p[i];
		for (int k = 0; k < 8; k++)
			c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
	}
	return c;
}

void be(std::string &out, uint32_t v)
{
	for (int s = 24; s >= 0; s -= 8)
		out.push_back((char)(v >> s & 255));
}

} // namespace

} // namespace herbgen
