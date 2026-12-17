// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/render/sound/catalogue.h"
#include <iosfwd>
#include <optional>

// A block's sound facts on the wire (sprint 163): what the server derived from its matter (server/game/sound),
// sent with its definition so the client finds its sounds. None: a block with no matter makes no sound.
namespace sound_wire {
void write(std::ostream &os, const std::optional<sound::Matter> &m);
// Throws SerializationError for what the server could never have sent.
std::optional<sound::Matter> read(std::istream &is);
} // namespace sound_wire
