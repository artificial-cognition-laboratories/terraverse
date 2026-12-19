// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/engine/runtime/state/map/block/mapnode.h"
#include <memory>
#include <vector>

class ITextureSource;
class NodeDefManager;
namespace video { class ITexture; class IVideoDriver; }

namespace far {

/*
	The grain of the blocks' textures, for a far cell to wear (sprint 146): each block's top and side, read once as
	the near world draws them (its overlay over it), as how much lighter or darker each texel is than the texture's
	mean, a layer each of an array the far view owns (mipmapped: far off, every texel the mean, so no grain). The far
	shader multiplies a cell's colour by it, so the colour stays the palette's (its tint by the node's colour too),
	and a see-through texel has none. (The near ground's own array, shared, wore overlays black and blue, and its
	tints were the node's, not the definition's.)
	  layer texel: grey, its brightness over the mean, halved (0..2 as 0..1)
*/
class Grain
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		ITextureSource *tsrc;
		const NodeDefManager *ndef;
		const std::vector<content_t> &blocks; // what the far view can show (blocksIn)
	};
	// Throws when a face's texture won't make a picture.
	static std::unique_ptr<Grain> boot(Opts o);
	~Grain();
	Grain(const Grain &) = delete;
	Grain &operator=(const Grain &) = delete;

	static constexpr int SIZE = 16;        // a layer's texels across
	static constexpr u32 NONE = 0xffffff;  // a block with none
	static constexpr u32 SIDE = 4096;      // a block's layers: top + side · SIDE (24 bits: a float's exact)

	u32 of(content_t c) const { return c < m_layers.size() ? m_layers[c] : NONE; }
	video::ITexture *texture() const { return m_texture; }

private:
	explicit Grain(video::IVideoDriver *driver) : m_driver(driver) {}
	video::IVideoDriver *m_driver;
	std::vector<u32> m_layers;
	video::ITexture *m_texture = nullptr;
};

} // namespace far
