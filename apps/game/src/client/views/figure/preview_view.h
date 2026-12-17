// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/preview.h"
#include <memory>
#include <optional>
#include <rect.h>
#include <string>

namespace video { class IVideoDriver; }

/*
	The debugger's Body tab's viewer (sprint 130): one move played on the spot (figure::Preview), in a box of the
	window the page leaves for it, on a floor that goes by at a stride's pace. Seen from wherever it's orbited to,
	as a body, a skeleton or both; slowed, or held still. Behind it, if asked, a ghost of the same move as it ships.
*/
class PreviewView
{
public:
	// Where it's seen from: `yaw` radians round it (0 from in front), `pitch` up over it, `zoom` × the distance that
	// frames it.
	struct Orbit
	{
		float yaw = 1.5707963f, pitch = 0.18f, zoom = 1;
	};
	enum class Shows { BODY = 1, SKELETON = 2, BOTH = 3 };
	struct Opts
	{
		const figure::Library &library; // the live one: what's chosen is what it plays
	};
	explicit PreviewView(Opts o);
	~PreviewView();

	void place(core::recti rect) { m_rect = rect; } // window pixels
	void show() { m_shown = true; }
	void hide();
	// What to play, from its start: one of a role's variants, whether it's active or not. `ghost`: another, behind.
	void play(const std::string &role, const std::string &variant, const std::optional<std::string> &ghost);
	void pace(float legs);   // a stride's, legs/s; below 0, its own
	void speed(float times); // 1 as it's played; less, slowed
	void hold(bool held);    // still, where it is
	void orbit(Orbit o) { m_orbit = o; }
	void shows(Shows s) { m_shows = s; }

	void draw(video::IVideoDriver *driver);

private:
	void floor(video::IVideoDriver *driver, float along);
	void skeleton(video::IVideoDriver *driver, const figure::Bones &bones);

	const figure::Library &m_library;
	std::unique_ptr<figure::Library> m_main_library; // (its own: the variant it shows chosen in it)
	std::optional<figure::Preview> m_main;
	std::unique_ptr<figure::Library> m_ghost_library; // (its own: the variant it shows chosen in it)
	std::optional<figure::Preview> m_ghost;
	std::string m_role;
	float m_pace = -1, m_speed = 1;
	bool m_held = false, m_shown = false;
	Orbit m_orbit;
	Shows m_shows = Shows::BODY;
	float m_along = 0;  // nodes the floor's gone by
	core::recti m_rect;
	u64 m_last = 0; // ms, when it was last posed
};
