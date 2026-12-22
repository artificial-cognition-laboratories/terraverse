// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/shell/lab/faunagen/faunagen.h"
#include "src/engine/platform/system/filesys.h"
#include <IImage.h>
#include <IVideoDriver.h>
#include <algorithm>

namespace lab {

namespace {

const u32 THUMB = 192;        // a favourite's thumbnail's side, pixels
const float TELL_EVERY = 0.2f; // s: how often the page hears how it's moving (and at once when its gait changes)

} // namespace

Faunagen::Faunagen(Opts opts) :
	m_opts(std::move(opts)),
	m_shelf(Shelf::boot({ /* file */ m_opts.file, /* check */ [](const Json::Value &s) { faunagen::specimen::read(s); } })),
	m_game(faunagen::Game::boot({ /* file */ m_opts.game,
			/* thumbs */ fs::RemoveLastPathComponent(m_opts.file) + DIR_DELIM "species" })),
	m_main({ /* camera */ faunagen::View::Camera::Turned }),
	m_sounds(m_opts.sounds),
	m_intents(m_opts.shell)
{
	for (size_t i = 0; i < faunagen::Bench::NEIGHBOURS; i++)
		m_near.emplace_back(faunagen::View::Opts{ /* camera */ faunagen::View::Camera::Held });
	moved();
	verbs();
	speciesVerbs();
}

void Faunagen::draw(const Frame &frame)
{
	const float dt = std::clamp(frame.dtime, 0.0f, 0.1f);
	m_sounds.step(dt);
	m_main.look(m_look);
	m_main.step(dt, m_walk);
	m_main.draw(frame.driver);
	if (m_thumb)
		thumbnail(frame.driver);
	for (faunagen::View &view : m_near) {
		view.look(m_look);
		view.step(dt, m_walk);
		view.draw(frame.driver);
	}
	report(dt);
}

bool Faunagen::mouse(const SEvent &event)
{
	return m_main.handle(event);
}

std::string Faunagen::caller() const
{
	return m_editing.value_or(m_bench.current().preset);
}

// What the page shows: the bench's creature and moves, what its body comes to, and how it's walked
Json::Value Faunagen::state() const
{
	Json::Value out = m_bench.describe();
	Json::Value &presets = out["presets"] = Json::Value(Json::arrayValue);
	for (const fauna::PlanRow &row : fauna::plans())
		for (const fauna::Preset &p : row.presets) {
			Json::Value preset;
			preset["id"] = p.name;
			preset["plan"] = row.id;
			presets.append(preset);
		}
	Json::Value &walk = out["walk"];
	walk["speed"] = m_walk.speed;
	walk["turn"] = m_walk.turn;
	walk["ground"] = faunagen::GROUNDS[(size_t)m_walk.ground].id;
	Json::Value &grounds = out["grounds"] = Json::Value(Json::arrayValue);
	for (const faunagen::GroundRow &g : faunagen::GROUNDS) {
		Json::Value row;
		row["id"] = g.id;
		row["label"] = g.label;
		grounds.append(row);
	}
	out["look"] = faunagen::LOOKS[(size_t)m_look].id;
	Json::Value &looks = out["looks"] = Json::Value(Json::arrayValue);
	for (const faunagen::LookRow &l : faunagen::LOOKS) {
		Json::Value row;
		row["id"] = l.id;
		row["label"] = l.label;
		looks.append(row);
	}
	// the creature open on the bench, and whether the bench has moved from it since it was saved
	if (m_editing && m_game->has(*m_editing)) {
		out["editing"]["name"] = *m_editing;
		out["editing"]["changed"] = faunagen::specimen::json(m_bench.current()) != faunagen::specimen::json(m_game->specimenOf(*m_editing));
	} else {
		out["editing"] = Json::Value();
	}
	const fauna::Creature creature = faunagen::specimen::creature(m_bench.current());
	const fauna::Rig rig = fauna::rig(creature);
	Json::Value &body = out["body"];
	body["mass"] = rig.mass;
	body["height"] = rig.height;
	body["hip"] = rig.hip;
	body["top"] = fauna::gait::top(rig);
	body["flies"] = !rig.wings.empty();
	body["strikes"] = !rig.arms.empty();
	out["sounds"] = m_sounds.of(caller(), rig.wings.empty() ? std::nullopt : std::optional<float>(rig.mass));
	Json::Value &gaits = body["gaits"] = Json::Value(Json::arrayValue);
	for (const fauna::Gait g : rig.gaits) {
		const fauna::GaitRow &row = fauna::gaitRow(g);
		Json::Value gait;
		gait["id"] = row.id;
		gait["from"] = fauna::gait::speed(row.froude, rig.hip); // m/s it changes up to this at
		gaits.append(gait);
	}
	return out;
}

// The bench moved: what each view shows now
void Faunagen::moved()
{
	const faunagen::Specimen &current = m_bench.current();
	m_main.show(faunagen::specimen::hash(current), current);
	const std::vector<faunagen::Specimen> &near = m_bench.neighbours();
	for (size_t i = 0; i < m_near.size() && i < near.size(); i++)
		m_near[i].show(faunagen::specimen::hash(near[i]), near[i]);
}

// How the main view's creature is moving, to the page: a few times a second, and at once when it changes gait (or
// how it's flying)
void Faunagen::report(float dt)
{
	m_since += dt;
	if (const std::optional<fauna::Flyer::Readout> flight = m_main.flight()) {
		const char *id = fauna::flyingId(flight->flying);
		if (m_since < TELL_EVERY && m_told == id)
			return;
		m_since = 0;
		m_told = id;
		Json::Value message;
		message["kind"] = "faunagen";
		message["event"] = "flying";
		message["flying"] = id;
		message["speed"] = flight->speed;
		message["power"] = flight->power;
		message["beat"] = flight->beat;
		message["bank"] = flight->bank;
		m_opts.shell.send(message);
		return;
	}
	const std::optional<fauna::Walker::Readout> read = m_main.readout();
	if (!read)
		return;
	const char *id = fauna::gaitRow(read->gait).id;
	if (m_since < TELL_EVERY && m_told == id)
		return;
	m_since = 0;
	m_told = id;
	Json::Value message;
	message["kind"] = "faunagen";
	message["event"] = "walking";
	message["gait"] = fauna::gaitRow(read->gait).id;
	message["speed"] = read->speed;
	message["froude"] = read->froude;
	message["stride"] = read->stride;
	message["cadence"] = read->cadence;
	Json::Value &down = message["down"] = Json::Value(Json::arrayValue);
	for (bool d : read->down)
		down.append(d);
	m_opts.shell.send(message);
}

// A favourite's or a creature's thumbnail: the main view as just drawn (the page not yet over it), its middle square
void Faunagen::thumbnail(video::IVideoDriver *driver)
{
	const core::recti &r = m_main.rect();
	if (r.getArea() <= 0)
		return; // (not shown yet: the next frame's)
	const Thumb thumb = *m_thumb;
	const std::string &id = thumb.id;
	m_thumb.reset();
	video::IImage *screen = driver->createScreenShot();
	if (!screen)
		throw std::runtime_error("faunagen lab: the driver gave no screenshot for " + id + "'s thumbnail");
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
		throw std::runtime_error("faunagen lab: couldn't write " + path);
	if (favourite)
		m_shelf->thumbed(id);
	else
		m_game->thumbed(id);
	Json::Value message;
	message["kind"] = "faunagen";
	message["event"] = favourite ? "favourites" : "species";
	m_opts.shell.send(message);
}

} // namespace lab
