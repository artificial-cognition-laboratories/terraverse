// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/film/exposure.h"
#include "src/client/app/film/order.h"
#include <functional>
#include <map>

class Camera;

namespace film {

/*
	What's over the picture: which pieces are up at a time, told to the page, which draws each as it
	is at that moment (interface/src/film). Filmed, the page marks what it paints with the frame's
	number, in its top left corner, so the frame's kept only once it's that frame's (Chromium paints
	when it's ready): `marked` finds the mark, and `unmark` puts back what was under it.
*/
class Overlay
{
public:
	struct Opts
	{
		std::vector<Over> over;
		// where a body is, nodes; none once it's gone
		std::function<std::optional<v3f>(u16)> body;
		// whether nothing solid's between the camera and a place, nodes
		std::function<bool(const v3f &)> clear;
		// the page's `film` value
		std::function<void(const Json::Value &)> page;
	};
	explicit Overlay(Opts o);

	void cue(const std::string &name, float at) { m_cues.emplace(name, at); }
	// Whether anything's up, `t` s in
	bool any(float t) const;
	// The page told what's up at `t`, as frame `n`; `marking` it (filmed), or not (played)
	void tell(float t, u32 n, const Camera &camera, bool marking);
	// The page's own again
	void leave() { o.page(Json::Value()); }

	static bool marked(const Picture &shown, u32 n);
	static void unmark(Picture &shown, const Picture &under);

private:
	std::optional<float> since(const Over &one, float t) const; // s it's been up; none: it isn't
	Opts o;
	std::map<std::string, float> m_cues;
};

} // namespace film
