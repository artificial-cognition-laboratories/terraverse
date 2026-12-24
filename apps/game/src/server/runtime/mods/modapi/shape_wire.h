// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/shape/shape.h"
#include <optional>
#include <string>

namespace modapi::shape_wire {

// A shape as the wire carries it (sprint 197): 256 rows of sixteenths, y then z, each two bytes little-endian,
// before base64. What world.set and world.fill are given, and what world.copy keeps of a cut node.
constexpr size_t BYTES = shape::STEPS * shape::STEPS * 2;

std::string encode(const shape::Shape &s);
// None where it's whole: the block fills its node. Throws sidecar::Refusal where it's the wrong size or empty.
std::optional<shape::Shape> decode(const std::string &bytes);

} // namespace modapi::shape_wire
