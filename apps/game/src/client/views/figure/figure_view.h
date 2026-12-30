// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/figure/figure.h"
#include "src/client/views/figure/figure_mesh.h"
#include <IEventReceiver.h>
#include <rect.h>
#include <string>
#include <vector>

namespace video { class IVideoDriver; }

/*
	A figure standing in a box of the window, as the page leaves room for it (the inventory's well):
	posed as the game poses one standing still, so it breathes and settles as yours does, on its own
	night, and turned round by dragging across it.
*/
class FigureView
{
public:
	// Playing `motion`; it must outlive this.
	explicit FigureView(const figure::Library &motion) : m_posing(motion) {}
	// Where it draws (window pixels).
	void place(core::recti rect) { m_rect = rect; }
	void show() { m_shown = true; }
	void hide();
	bool shown() const { return m_shown; }

	// These on it, in place of what it wore: copied into its meshes.
	void wear(const std::vector<const worn::Piece *> &pieces);

	void draw(video::IVideoDriver *driver);
	// The mouse the page left: a drag across it turns it. Whether it was ours.
	bool handle(const SEvent &event);

private:
	// One piece on one bone (figure::Bone's name), in its frame
	struct Fitted
	{
		std::string bone;
		std::vector<figure_mesh::Mesh> meshes;
	};
	figure::Bones posed();

	std::vector<Fitted> m_worn;
	figure_mesh::Linings m_linings;
	figure::Posing m_posing;
	core::recti m_rect;
	bool m_shown = false;
	float m_yaw = 0.45f; // the camera's way round it (radians): a little to its left, so it reads as solid
	bool m_dragging = false;
	s32 m_mouse_x = 0;
	u64 m_last = 0; // ms, when it was last posed
};
