// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/voxels/voxels.h"

namespace scene { struct SMesh; }
namespace video { class ITexture; }

/*
	held: a hand-sized thing's voxels as a mesh (sprint 132), what the hand draws in place of
	an extruded icon. One buffer of the faces that show, each its cell's colour, lit by the
	object shader. Sized as an extruded icon is: sixteen cells (a metre) span one unit, centred.
*/
namespace held {

// A new mesh (the caller drops it), textured `white` so the colour is the vertices'.
scene::SMesh *mesh(const voxels::Voxels &v, video::ITexture *white);

// The same as a machine's part (sprint 142): in the part's own frame (BS), its grid's corner
// node at the origin, the shape turned to the machine's axes (parts::turned).
scene::SMesh *part(const voxels::Voxels &v, video::ITexture *white);

} // namespace held
