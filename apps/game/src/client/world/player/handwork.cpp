// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/player/handwork.h"
#include "src/client/app/output/sound/audio.h"
#include "src/engine/build/define/content/nodedef.h"
#include "src/engine/platform/util/math/numeric.h"

Handwork::Handwork(Opts o) :
	m_audio(o.audio),
	m_nodes(o.nodes)
{}

void Handwork::struck(std::string_view event, v3s16 p, MapNode n)
{
	const std::optional<sound::Matter> &matter = m_nodes.get(n).sound;
	if (matter)
		m_audio.play({/* event */ event, /* matter */ *matter, /* at */ intToFloat(p, 1.0f), /* force */ 1.0f, /* own */ true});
}
