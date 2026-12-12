// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/views/game/far/draw_state.h"

namespace far {

void Uniforms::onSetUniforms(video::IMaterialRendererServices *services)
{
	m_cut_pixel.set(&m_state->cut, services);
	m_share.set(&m_state->share, services);
	m_sea.set(&m_state->sea, services);
	m_place_vertex.set(m_state->place, services);
	m_place_pixel.set(m_state->place, services);
	m_air.set(&m_state->air, services);
	m_behind.set(&m_state->behind, services);
	m_under.set(&m_state->under, services);
	m_level.set(&m_state->level, services);
	m_mask.set(&m_state->mask, services);
	m_mask_shift.set(m_state->mask_shift, services);
	m_mask_size.set(m_state->mask_size, services);
	m_mask_base.set(&m_state->mask_base, services);
	m_layer.set(&m_state->layer, services);
	m_range.set(&m_state->range, services);
	m_show_mask.set(&m_state->show_mask, services);
	m_boxes.set(&m_state->boxes, services);
	m_cell.set(&m_state->cell, services);
	m_water.set(&m_state->water, services);
	m_hole.set(m_state->hole, services);
	m_first.set(&m_state->first, services);
	m_smooth.set(&m_state->smooth, services);
	m_tint.set(&m_state->tint, services);
	m_scale.set(&m_state->scale, services);
	m_origin.set(m_state->origin, services);
	m_blocks.set(m_state->blocks, services);
}

} // namespace far
