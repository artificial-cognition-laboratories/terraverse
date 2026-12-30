// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/platform/base/irrlichttypes.h"
#include "library/render/camera/camera.h"
#include <array>
#include <json/json.h>
#include <optional>
#include <string>
#include <vector>

namespace film {

// Something drawn over the picture: a piece of the page's (a stock one, or a mod's), its props, and when.
struct Over
{
	std::string key;         // its own within the shot
	std::string piece;       // "ui:title", "my_mod:label"
	Json::Value props;
	float at = 0;            // s into the shot, or into its cue
	std::string cue;         // none: the shot's start
	float seconds = 0;
	bool pinned = false;     // kept on a place in the world,
	u16 pin_body = 0;        // from a body's, when not 0
	v3f pin;                 // nodes
};

// How a shot's kept, when it's filmed rather than played.
struct Take
{
	std::string out;         // the file (or pipe) its frames are written to: RGB, 8 bits, top row first
	u32 width = 0, height = 0; // the window's, or it's refused: whoever reads the file counts on it
	float fps = 60;
	u32 sub = 1;             // pictures a frame, averaged
	float shutter = 0.5f;    // the share of a frame it's open for
	bool graphics = true;    // with what's over the picture
	std::vector<u32> only;   // these frames alone, in order; none: every one
};

// A shot to play, as the server sends it (TOCLIENT_UI "camera").
struct Order
{
	std::string id;          // said back to the server as it starts and ends
	camera::Track track;
	u16 places_body = 0, looks_body = 0; // whose places the track's are from; 0: the world's own
	float lag = 0;           // s it trails them by
	std::optional<std::array<double, 2>> days; // the sky's date over it, in the engine's days; none: the world's
	float aperture = 0;      // f-number; 0: everything sharp
	float focus = 0;         // nodes to what's sharp; 0: what it looks at
	std::vector<Over> over;
	std::optional<Take> take; // none: played live, for whoever's there
};

// Read from the server's JSON. Throws SerializationError for anything that isn't one.
Order readOrder(const Json::Value &v);

} // namespace film
