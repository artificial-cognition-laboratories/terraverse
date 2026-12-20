// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/grain.h"
#include "src/client/render/textures/texturesource.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/build/define/content/nodedef.h"
#include <IImage.h>
#include <IVideoDriver.h>
#include <algorithm>
#include <map>

namespace far {

namespace {
// a face's texture as the near world draws it: its overlay over it
std::string faceName(const ContentFeatures &f, int k);
// its grain: each texel's brightness over the mean of the opaque ones, halved, SIZE × SIZE (nearest); a see-through
// texel 1
video::IImage *grainOf(video::IVideoDriver *driver, video::IImage *picture);
} // namespace

std::unique_ptr<Grain> Grain::boot(Opts o)
{
	std::unique_ptr<Grain> g(new Grain(o.driver));
	g->m_layers.assign(o.ndef->size(), NONE);
	std::map<std::string, u32> made; // a texture's layer (many blocks share one)
	std::vector<video::IImage *> layers;
	const auto layerOf = [&](const std::string &name) {
		auto it = made.find(name);
		if (it != made.end())
			return it->second;
		video::IImage *picture = o.tsrc->getImage(name);
		if (!picture)
			throw BaseException("far grain: texture '" + name + "' makes no picture");
		layers.push_back(grainOf(o.driver, picture));
		picture->drop();
		return made[name] = (u32)layers.size() - 1;
	};
	for (const content_t id : o.blocks) {
		if (id == CONTENT_IGNORE || id == CONTENT_AIR || id >= g->m_layers.size())
			continue;
		const ContentFeatures &f = o.ndef->get(id);
		if (f.tiledef[0].name.empty() || f.tiledef[2].name.empty())
			continue; // (the palette refuses these: Palette::live)
		const u32 top = layerOf(faceName(f, 0)), side = layerOf(faceName(f, 2));
		if (top >= SIDE || side >= SIDE)
			throw BaseException("far grain: more than 4096 textures");
		g->m_layers[id] = top + side * SIDE;
	}
	if (!layers.empty()) {
		g->m_texture = o.driver->addArrayTexture("far grain", layers.data(), (u32)layers.size());
		for (video::IImage *l : layers)
			l->drop();
		if (!g->m_texture)
			throw BaseException("far grain: could not make its array texture");
	}
	return g;
}

Grain::~Grain()
{
	if (m_texture)
		m_driver->removeTexture(m_texture);
}

namespace {

std::string faceName(const ContentFeatures &f, int k)
{
	const std::string &overlay = f.tiledef_overlay[k].name;
	return overlay.empty() ? f.tiledef[k].name : f.tiledef[k].name + "^(" + overlay + ")";
}

video::IImage *grainOf(video::IVideoDriver *driver, video::IImage *picture)
{
	const core::dimension2du d = picture->getDimension();
	const auto at = [&](int x, int y) { return picture->getPixel((u32)x * d.Width / Grain::SIZE, (u32)y * d.Height / Grain::SIZE); };
	const auto bright = [](video::SColor c) { return 0.2126f * c.getRed() + 0.7152f * c.getGreen() + 0.0722f * c.getBlue(); };
	double sum = 0;
	int opaque = 0;
	for (int y = 0; y < Grain::SIZE; y++)
		for (int x = 0; x < Grain::SIZE; x++)
			if (at(x, y).getAlpha() >= 128) {
				sum += bright(at(x, y));
				opaque++;
			}
	const float mean = opaque ? (float)(sum / opaque) : 0.f;
	video::IImage *out = driver->createImage(video::ECF_A8R8G8B8, { (u32)Grain::SIZE, (u32)Grain::SIZE });
	for (int y = 0; y < Grain::SIZE; y++)
		for (int x = 0; x < Grain::SIZE; x++) {
			const video::SColor c = at(x, y);
			const float ratio = c.getAlpha() >= 128 && mean > 1.f ? bright(c) / mean : 1.f;
			const u32 v = (u32)std::clamp(ratio * 127.5f + 0.5f, 0.f, 255.f);
			out->setPixel((u32)x, (u32)y, video::SColor(255, v, v, v));
		}
	return out;
}

} // namespace

} // namespace far
