// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/runtime/state/map/natural/natural.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <sstream>

namespace natural {

namespace {

// the compression the hash is taken at: any fixed level gives the same bytes from the same block
constexpr int LEVEL = 0;

} // namespace

std::string bytesOf(MapBlock &block, u8 version)
{
	std::ostringstream os(std::ios_base::binary);
	block.serialize(os, version, false, LEVEL);
	block.serializeNetworkSpecific(os);
	return os.str();
}

u64 hashOf(const std::string &bytes)
{
	u64 h = 0xcbf29ce484222325ull;
	for (unsigned char c : bytes) {
		h ^= c;
		h *= 0x100000001b3ull;
	}
	return h ? h : 1;
}

} // namespace natural
