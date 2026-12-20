// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/breaking/looks.h"

#include "src/client/render/textures/texturesource.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/system/log.h"
#include <IImage.h>

namespace breaking {

namespace {
constexpr int SIDE_TILE = 2, TOP_TILE = 0; // a node's tiles: top, bottom, then its sides
const video::SColor UNREAD(255, 128, 128, 128);
} // namespace

video::SColor Looks::of(content_t content, u8 param2, v3s16 in)
{
	const Pictures &p = pictures(content);
	const bool outside = in.X == 0 || in.X == 15 || in.Z == 0 || in.Z == 15;
	// a side's texel by how far along the face it is and how high; the top's, by where it is under it
	const video::SColor texel = outside ? p.side[(15 - in.Y) * 16 + (in.X == 0 || in.X == 15 ? in.Z : in.X)]
										: p.top[(15 - in.Z) * 16 + in.X];
	const video::SColor tint = p.palette && param2 < p.palette->size() ? (*p.palette)[param2] : p.colour;
	return video::SColor(255, texel.getRed() * tint.getRed() / 255, texel.getGreen() * tint.getGreen() / 255,
			texel.getBlue() * tint.getBlue() / 255);
}

const Looks::Pictures &Looks::pictures(content_t content)
{
	auto it = m_read.find(content);
	if (it != m_read.end())
		return it->second;
	const ContentFeatures &f = o.ndef->get(content);
	// (a palette indexed by the whole of param2 only: the others share it with a rotation)
	const std::vector<video::SColor> *palette = f.param_type_2 == CPT2_COLOR && !f.palette_name.empty()
			? o.textures->getPalette(f.palette_name) : nullptr;
	Pictures p{ face(f.tiledef[SIDE_TILE].name, f.name), face(f.tiledef[TOP_TILE].name, f.name), palette, f.color };
	return m_read.emplace(content, p).first->second;
}

Looks::Face Looks::face(const std::string &tile, const std::string &block)
{
	Face out;
	video::IImage *image = tile.empty() ? nullptr : o.textures->getImage(tile);
	if (!image) {
		warningstream << "breaking: " << block << "'s tile \"" << tile << "\" can't be read: its chips are grey" << std::endl;
		out.fill(UNREAD);
		return out;
	}
	const core::dimension2d<u32> size = image->getDimension();
	for (u32 y = 0; y < 16; y++)
		for (u32 x = 0; x < 16; x++)
			out[y * 16 + x] = image->getPixel(x * size.Width / 16, y * size.Height / 16);
	image->drop();
	return out;
}

} // namespace breaking
