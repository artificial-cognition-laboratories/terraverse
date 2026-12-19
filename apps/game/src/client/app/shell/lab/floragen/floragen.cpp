// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/floragen/floragen.h"
#include "src/client/app/shell/lab/floragen/ground.h"
#include "src/client/app/shell/lab/floragen/sizes.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/build/define/species/species.h"
#include <IImage.h>
#include <IVideoDriver.h>
#include <algorithm>

namespace lab {

namespace {

const int WORKERS = 3;      // threads growing plants
const u32 THUMB = 192;      // a favourite's thumbnail's side, pixels

} // namespace

Floragen::Floragen(Opts opts) :
	m_opts(std::move(opts)),
	m_grower({ /* workers */ WORKERS }),
	m_shelf(Shelf::boot({ /* file */ m_opts.file, /* check */ [](const Json::Value &s) { floragen::specimen::read(s); } })),
	m_game(floragen::Game::boot({ /* file */ m_opts.game,
			/* thumbs */ fs::RemoveLastPathComponent(m_opts.file) + DIR_DELIM "species" })),
	m_main({ /* camera */ floragen::View::Camera::Turned }),
	m_intents(m_opts.shell)
{
	for (size_t i = 0; i < floragen::Bench::NEIGHBOURS; i++)
		m_near.emplace_back(floragen::View::Opts{ /* camera */ floragen::View::Camera::Held });
	moved();
	verbs();
	speciesVerbs();
}

void Floragen::draw(const Frame &frame)
{
	for (Slot &slot : m_slots) // (asked for first, so all of them grow while the views draw)
		m_grower.get(slot.hash, slot.specimen, m_look);
	const auto show = [&](floragen::View &view, const Slot &slot) { view.show(m_grower.get(slot.hash, slot.specimen, m_look)); };
	show(m_main, m_slots[0]);
	// the page told what the main view's plant came to, once it's grown
	if (std::shared_ptr<const floragen::Plant> grown = m_grower.get(m_slots[0].hash, m_slots[0].specimen, m_look); grown && grown != m_drawn) {
		m_drawn = grown;
		Json::Value message;
		message["kind"] = "floragen";
		message["event"] = "drawn";
		message["quads"] = (Json::UInt64)grown->mesh.quads.size();
		message["leaves"] = (Json::UInt64)grown->leaves;
		message["grain"] = grown->grain;
		message["huge"] = grown->huge;
		m_opts.shell.send(message);
	}
	const floragen::Size &size = floragen::SIZES[m_size];
	m_main.cap(size.half > 0 ? std::optional(floragen::View::Cap{ size.half, size.tall }) : std::nullopt);
	m_main.draw(frame.driver);
	if (m_thumb)
		thumbnail(frame.driver);
	for (size_t i = 0; i < m_near.size(); i++) {
		show(m_near[i], m_slots[1 + i]);
		m_near[i].draw(frame.driver);
	}
	for (size_t i = 0; i < m_spread.size(); i++) {
		show(m_spread[i], m_slots[1 + m_near.size() + i]);
		m_spread[i].draw(frame.driver);
	}
}

bool Floragen::mouse(const SEvent &event)
{
	return m_main.handle(event);
}

// What the page shows: the bench's plant and moves, and the lab's own choices
Json::Value Floragen::state() const
{
	Json::Value out = m_bench.describe();
	// the species open on the bench, and whether the bench has moved from it since it was saved
	if (m_editing && m_game->has(*m_editing)) {
		flora::Lineage now = m_bench.current().lineage;
		now.name = *m_editing;
		out["editing"]["name"] = *m_editing;
		out["editing"]["changed"] = species::json(now) != species::json(m_game->lineageOf(*m_editing));
	} else {
		out["editing"] = Json::Value();
	}
	out["look"] = m_look == floragen::Look::Game ? "game" : "fine";
	out["size"] = floragen::SIZES[m_size].id;
	Json::Value &sizes = out["sizes"] = Json::Value(Json::arrayValue);
	for (const floragen::Size &s : floragen::SIZES) {
		Json::Value row;
		row["id"] = s.id;
		row["label"] = s.label;
		row["half"] = s.half;
		row["tall"] = s.tall;
		sizes.append(row);
	}
	Json::Value &grounds = out["grounds"] = Json::Value(Json::arrayValue);
	for (const floragen::ground::Shape &g : floragen::ground::shapes()) {
		Json::Value row;
		row["id"] = g.id;
		row["label"] = g.label;
		grounds.append(row);
	}
	Json::Value &presets = out["presets"] = Json::Value(Json::arrayValue);
	for (const flora::Preset &p : flora::presets()) {
		Json::Value row;
		row["id"] = p.id;
		row["label"] = p.label;
		row["group"] = p.group;
		presets.append(row);
	}
	return out;
}

// The bench moved: what each view shows now
void Floragen::moved()
{
	m_slots.clear();
	const auto slot = [&](const floragen::Specimen &s) { m_slots.push_back({ s, floragen::specimen::hash(s) }); };
	slot(m_bench.current());
	for (const floragen::Specimen &s : m_bench.neighbours())
		slot(s);
	for (const floragen::Specimen &s : m_bench.spread())
		slot(s);
	while (m_spread.size() < m_bench.spread().size())
		m_spread.emplace_back(floragen::View::Opts{ /* camera */ floragen::View::Camera::Held });
	while (m_spread.size() > m_bench.spread().size())
		m_spread.pop_back();
	m_grower.forget();
}

// A favourite's thumbnail: the main view as just drawn (the page not yet over it), its middle square, once it shows the
// plant favourited
void Floragen::thumbnail(video::IVideoDriver *driver)
{
	const core::recti &r = m_main.rect();
	if (m_thumb->hash != m_slots[0].hash) {
		m_thumb.reset(); // (moved on before it grew)
		return;
	}
	if (!m_grower.get(m_slots[0].hash, m_slots[0].specimen, m_look) || r.getArea() <= 0)
		return; // (still growing: the next frame's)
	const Thumb thumb = *m_thumb;
	const std::string &id = thumb.id;
	m_thumb.reset();
	video::IImage *screen = driver->createScreenShot();
	if (!screen)
		throw std::runtime_error("floragen lab: the driver gave no screenshot for " + id + "'s thumbnail");
	const s32 side = std::min(r.getWidth(), r.getHeight());
	const core::vector2di from(r.UpperLeftCorner.X + (r.getWidth() - side) / 2, r.UpperLeftCorner.Y + (r.getHeight() - side) / 2);
	video::IImage *cut = driver->createImage(video::ECF_A8R8G8B8, core::dimension2du(side, side));
	screen->copyTo(cut, core::vector2di(0, 0), core::recti(from, core::dimension2di(side, side)));
	video::IImage *small = driver->createImage(video::ECF_A8R8G8B8, core::dimension2du(THUMB, THUMB));
	cut->copyToScalingBoxFilter(small);
	const bool favourite = thumb.of == Thumb::Of::Favourite;
	const std::string path = favourite ? m_shelf->thumb(id) : m_game->thumb(id);
	fs::CreateAllDirs(fs::RemoveLastPathComponent(path));
	const bool written = driver->writeImageToFile(small, path.c_str());
	screen->drop();
	cut->drop();
	small->drop();
	if (!written)
		throw std::runtime_error("floragen lab: couldn't write " + path);
	if (favourite)
		m_shelf->thumbed(id);
	else
		m_game->thumbed(id);
	Json::Value message;
	message["kind"] = "floragen";
	message["event"] = favourite ? "favourites" : "species";
	m_opts.shell.send(message);
}

} // namespace lab
