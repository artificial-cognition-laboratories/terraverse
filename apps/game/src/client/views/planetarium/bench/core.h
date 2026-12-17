// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "irr_ptr.h"
#include "library/platform/base/irrlichttypes_bloated.h"
#include <SMaterial.h>
#include <matrix4.h>

#include <CMeshBuffer.h>
namespace video { class IVideoDriver; }

namespace planetarium {

/*
	Holes shown as holes (bench/look.h): a magenta ball just under the sea, drawn with the land, so wherever no tile's
	land is drawn it shows, never space's black, and a crack between tiles can't pass for a shadow.
*/
class Core
{
public:
	Core();
	// the ball for a body whose sea is `sea` blocks from its centre, the centre at `centre` (scene units), in the
	// land's own material (its vertices' colour: Lit's, untextured)
	void draw(video::IVideoDriver *driver, const video::SMaterial &land, double sea, const v3f &centre);

private:
	irr_ptr<scene::SMeshBuffer> m_sphere;
};

} // namespace planetarium
