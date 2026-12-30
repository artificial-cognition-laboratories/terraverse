// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/film/quiet.h"
#include "library/platform/trace/trace.h"
#include "src/engine/platform/network/networkprotocol.h"

namespace film {

namespace {
struct Ids
{
	u32 decode = trace::intern("Blocks: to decode [#]"), mesh = trace::intern("Mesh asks: waiting [#]"),
		upload = trace::intern("Client: meshes to upload [#]"), drawn = trace::intern("Draw list: drawn [#]"),
		chosen = trace::intern("Far view: tiles chosen [#]"), pending = trace::intern("Far view: tiles pending [#]"),
		holes = trace::intern("Far view: holes [#]"), unready = trace::intern("Far view: stand-ins not ready [#]"),
		standins = trace::intern("Far view: stand-ins in sight [#]");
};
}

bool Quiet::step(bool planet)
{
	static const Ids id;
	bool quiet = false;
	for (const trace::Frame &frame : trace::framesSince(m_frame)) {
		m_frame = frame.id;
		bool arrived = false;
		for (const trace::net::Total &t : frame.net)
			arrived = arrived || (t.dir == trace::net::Dir::In && t.count > 0 && (t.command == TOCLIENT_BLOCKDATA || t.command == TOCLIENT_NATURAL || t.command == TOCLIENT_UNMADE));
		double decode = m_decode, mesh = m_mesh, waiting = 0;
		for (const auto &[name, value] : frame.counters) {
			if (name == id.decode) decode = value;
			else if (name == id.mesh) mesh = value;
			else if (name == id.drawn) m_drawn = value; // (told only when the list's made again)
			else if (name == id.chosen) m_chosen = value;
			else if (name == id.upload || name == id.pending || name == id.holes || name == id.unready || name == id.standins) waiting += value;
		}
		// (what waits to be decoded or meshed is on its way only while it moves: at the edge, blocks wait on
		// neighbours that never come)
		quiet = !arrived && waiting == 0 && decode == m_decode && mesh == m_mesh && m_drawn > 0 && (m_chosen > 0 || !planet);
		if (!quiet)
			m_why = std::string(arrived ? "land arriving, " : "") + std::to_string((int)waiting) + " waiting, " + std::to_string((int)decode) + " to decode, " +
					std::to_string((int)mesh) + " to mesh, " + std::to_string((int)m_drawn) + " drawn, " + std::to_string((int)m_chosen) + " far tiles";
		m_decode = decode;
		m_mesh = mesh;
	}
	return quiet;
}

} // namespace film
