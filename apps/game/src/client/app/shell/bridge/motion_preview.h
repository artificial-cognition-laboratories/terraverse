// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/views/figure/preview_view.h"
#include <json/json.h>
#include <optional>
#include <string>

namespace shell {

class Debugger;
class Inspectors;

/*
	The Body tab's viewer (sprint 130): PreviewView drawn under the debugger's page, where the page leaves room for
	it, playing what the page asks. Its controls come as an inspector's ("preview"):

	  rect   { x, y, width, height, scale }: the page's box for it (its own pixels), or null: hidden
	  play   { role, variant, ghost }: one of a role's variants, from its start, active or not; ghost, another behind
	         (or null)
	  pace   a stride's, legs/s (below 0: its own)    speed  1 as played, less slowed    hold  true: still
	  orbit  { yaw, pitch, zoom }: where it's seen from (PreviewView::Orbit)
	  shows  { body, skeleton }: what of it's drawn, either or both
*/
class MotionPreview
{
public:
	struct Opts
	{
		Inspectors &inspectors;
		Debugger &debugger;
		const figure::Library &library;
	};
	explicit MotionPreview(Opts o);
	~MotionPreview();
	MotionPreview(const MotionPreview &) = delete;
	MotionPreview &operator=(const MotionPreview &) = delete;

private:
	Json::Value describe() const;
	std::optional<std::string> act(const std::string &control, const Json::Value &value);

	Inspectors &m_inspectors;
	Debugger &m_debugger;
	PreviewView m_view;
	std::optional<core::recti> m_rect; // in the page's pixels: drawn at the panel's corner and on
	std::string m_role, m_variant;
	std::optional<std::string> m_ghost;
	float m_pace = -1, m_speed = 1;
	bool m_held = false;
	PreviewView::Orbit m_orbit;
	bool m_body = true, m_skeleton = false;
	int m_underlay = 0;
};

} // namespace shell
