// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes_bloated.h"
#include <S3DVertex.h>
#include <optional>
#include <vector>

namespace video { class IVideoDriver; }

namespace shell {

/*
	Quads in any direction, a colour at each corner, lit by which way it
	faces as the scene's boxes are (one light, top-left): a mesh made
	elsewhere (a plant's, flora::mesh), drawn as it's given. Rebuilt only
	when a new version comes.
*/
class Quads
{
public:
	struct Quad
	{
		v3f corner[4]; // counter-clockwise seen from outside
		v3f normal;
		video::SColor colour[4]; // each corner's
	};
	struct Mesh
	{
		std::vector<Quad> quads;
		u64 version = 0;
	};

	void set(std::optional<Mesh> mesh);
	void draw(video::IVideoDriver *driver);

private:
	struct Batch
	{
		std::vector<video::S3DVertex> vertices;
		std::vector<u16> indices;
	};
	std::optional<u64> m_version;
	std::vector<Batch> m_batches;
};

} // namespace shell
