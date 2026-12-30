// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/form/voxels/voxels.h"

namespace moving { struct Piece; }
namespace worn { struct Piece; }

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

// The same worn (sprint 205): in its bone's frame on the figure (BS), on one side of it (Fitting).
scene::SMesh *worn(const ::worn::Piece &piece, int side, video::ITexture *white);

// A gun's part (sprint 208): about the point it turns about, in the gun's frame at its true size (BS), its near side (+z, its
// right, as it's drawn side on with its muzzle to the right) to the right of who holds it: z turned over.
scene::SMesh *moving(const ::moving::Piece &piece, video::ITexture *white);

} // namespace held
