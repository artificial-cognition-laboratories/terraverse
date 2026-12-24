// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/server/runtime/mods/modapi/shape_wire.h"
#include "src/server/runtime/mods/sidecar/handlers.h"

namespace modapi::shape_wire {

std::string encode(const shape::Shape &s)
{
	std::string out(BYTES, '\0');
	for (int y = 0; y < shape::STEPS; y++)
		for (int z = 0; z < shape::STEPS; z++) {
			const size_t at = ((size_t)y * shape::STEPS + z) * 2;
			const uint16_t row = s.row(y, z);
			out[at] = char(row & 0xff);
			out[at + 1] = char(row >> 8);
		}
	return out;
}

std::optional<shape::Shape> decode(const std::string &bytes)
{
	if (bytes.size() != BYTES)
		throw sidecar::Refusal("ARGUMENT_INVALID", "a block's shape is 256 rows of sixteenths, 512 bytes");
	shape::Shape s;
	for (int y = 0; y < shape::STEPS; y++)
		for (int z = 0; z < shape::STEPS; z++) {
			const size_t at = ((size_t)y * shape::STEPS + z) * 2;
			s.setRow(y, z, (uint16_t)((uint8_t)bytes[at] | (uint8_t)bytes[at + 1] << 8));
		}
	if (s.empty())
		throw sidecar::Refusal("ARGUMENT_INVALID", "a block's shape fills none of it: set air instead");
	if (s.isWhole())
		return std::nullopt;
	return s;
}

} // namespace modapi::shape_wire
