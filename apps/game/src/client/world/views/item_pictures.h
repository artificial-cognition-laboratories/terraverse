// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <json/json.h>
#include <string>

namespace views {

// Where the page finds items' pictures (shell://item/): kept as they arrive from the server, one
// folder for every server joined (each named by its bytes, so two servers' never clash).
std::string itemDir();

// What the page shows each item as, drawn when its server was prepared (sprint 198; client/render/bake):
// its pictures (bake--ui-<hash>.png), kept in itemDir(), and their index (bake--ui.json). Nothing's
// drawn here. Main thread.
class ItemPictures
{
public:
	struct Opts { std::string dir = itemDir(); };
	explicit ItemPictures(Opts o);

	// Whether it's one of the page's: true once it's kept. One that can't be written or read throws.
	bool keep(const std::string &name, const std::string &data);

	// An item's { icon, faces: { top, bottom, side } | null } (the files' names), or null: it has nothing to draw.
	const Json::Value &of(const std::string &item) const;
	// Whether the index has arrived.
	bool received() const { return m_received; }

private:
	Opts m_opts;
	Json::Value m_index;
	bool m_received = false;
};

} // namespace views
