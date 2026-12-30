// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/figure.h"
#include "src/engine/build/define/items/worn.h"

/*
	A piece worn, on the figure (sprint 205): from its grid's cells to its bone's frame there (nodes, the figure's size).
	The figure faces +z with +x its right, and a piece is drawn as one facing the wearer sees it, so x turns over;
	a pair's piece is drawn for the left, and is its own mirror on the right.
*/
class Fitting
{
public:
	// `side`: 0 the right, 1 the left (as figure::Bones); a piece on a bone there's one of takes 1.
	Fitting(const worn::Piece &piece, int side) : m_piece(piece), m_x(side == 0 ? 1.f : -1.f) {}

	v3f at(v3f cell) const
	{
		const v3f p = (m_piece.at + cell * (16.f / m_piece.voxels.perMetre())) * (figure::FIGURE_SCALE / 16);
		return v3f(p.X * m_x, p.Y, p.Z);
	}
	v3f way(v3f normal) const { return v3f(normal.X * m_x, normal.Y, normal.Z); }
	// A face's two triangles, of its four corners (mirrored, they're wound the other way)
	std::array<u16, 6> wound() const
	{
		return m_x > 0 ? std::array<u16, 6>{ 0, 1, 2, 0, 2, 3 } : std::array<u16, 6>{ 0, 2, 1, 0, 3, 2 };
	}

private:
	const worn::Piece &m_piece;
	float m_x;
};
