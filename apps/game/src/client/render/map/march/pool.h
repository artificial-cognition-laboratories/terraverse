// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <array>
#include <vector>

namespace video { class IVideoDriver; class ITexture; }

namespace march {

/*
	The ground's textures, kept for the next block once a block's let go of
	them (sprint 164): deleting a texture stalled the driver 2-19 ms, and moving,
	blocks come and go every frame. A block's three are always the same shapes
	(Drawn), so one let go of is written over with the next one's, never deleted
	(but past what the busiest moment needed, SPARE a kind).
*/
class Pool
{
public:
	enum class Kind { Heights, Looks, Light };
	explicit Pool(video::IVideoDriver *driver);
	~Pool();
	Pool(const Pool &) = delete;
	Pool &operator=(const Pool &) = delete;

	// One of a kind holding `data` (its shape's whole, rows from the top), kept or made; thrown if it can't be made
	video::ITexture *take(Kind kind, const void *data);
	// One taken, given back for the next
	void give(Kind kind, video::ITexture *texture);

private:
	video::IVideoDriver *m_driver;
	std::array<std::vector<video::ITexture *>, 3> m_spare; // by Kind
	unsigned long long m_named = 0; // textures made: each one's name (the driver keeps them by it)
};

} // namespace march
