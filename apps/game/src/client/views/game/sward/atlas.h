// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/runtime/state/map/block/mapnode.h"
#include <optional>
#include <rect.h>
#include <unordered_map>

class NodeDefManager;
class ITextureSource;
namespace video { class IVideoDriver; class ITexture; }

namespace sward {

/*
	Every small plant's sprite in one texture (2026-12-23), so all of them are drawn in one call: each plantlike node's
	picture, each pixel blown up to a whole number of texels each way (so its pixels are all one size), in a slot SLOT
	texels square on a grid of them, so its mip levels down to a texel
	are its own and never bleed into the next. Each of those levels made here, not by the driver: its colour averaged
	over what's there, and its alpha scaled so as much of it stays drawn as at full size (alpha-tested, a level averaged
	plainly thins away to nothing with distance). Made once, at the start, on the main thread (the texture source's).
*/
class Atlas
{
public:
	struct Opts
	{
		video::IVideoDriver *driver;
		ITextureSource *textures;
		const NodeDefManager *ndef;
	};
	explicit Atlas(Opts o);
	~Atlas();
	Atlas(const Atlas &) = delete;
	Atlas &operator=(const Atlas &) = delete;

	static constexpr u32 SLOT = 64; // texels: a whole block's plant's picture (16 a quarter)
	// A node's sprite: its corners in the texture (u0, v0, u1, v1) and how tall its picture is to its width; none if it
	// has none
	struct Sprite
	{
		core::rectf uv;
		float tall = 1;
	};
	std::optional<Sprite> of(content_t content) const;
	video::ITexture *texture() const { return m_texture; }

private:
	Opts o;
	video::ITexture *m_texture = nullptr;
	std::unordered_map<content_t, Sprite> m_slots;
};

} // namespace sward
