// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include <string>

class MapBlock;

/*
	Natural land (sprint 145, phase 3): a block as the generator made it, which a client can make
	itself from the world code. A block is natural while its content hashes as it did when it was
	generated: the server sends that hash instead of the block, and the client, having made the
	same block, checks it. Anything that changed it (a dig, a mod, water settling, snow) changes
	its hash, and it's sent whole.
*/
namespace natural {

// The bytes a block is sent as (MapBlock::serialize for the network, and its network part).
std::string bytesOf(MapBlock &block, u8 version);

// Their hash (FNV-1a, 64 bits). Never 0: 0 means "not natural".
u64 hashOf(const std::string &bytes);

} // namespace natural
