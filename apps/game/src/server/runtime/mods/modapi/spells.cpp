#include "src/server/runtime/mods/modapi/spells.h"

#include "src/server/server.h"
#include "src/engine/engine.h"
#include "src/engine/runtime/state/terra.h"
#include "src/server/runtime/mods/modapi/ui.h"
#include "src/server/runtime/mods/sidecar/msgpack.h"

namespace modapi {

namespace {
constexpr size_t REASON_MOST = 120;
constexpr double SHOWN = 2; // s a refusal's toast stays
}

Spells::Spells(Opts o) :
	m_server(o.server),
	m_outbox(o.outbox),
	m_ui(o.ui)
{}

sidecar::Entries Spells::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::Refusal;
	namespace answers = sidecar::answers;
	return {
		// [player, item, reason]: locked for them, or let go with no reason
		{ Call::MagicLock, [this](const Args &a) {
			magic::Magic *magic = m_server.terra().magic.get();
			if (!magic)
				throw Refusal("NOT_WIRED", "no spells run on this server");
			if (!magic->lock(a.string(0), a.string(1), a.string(2).substr(0, REASON_MOST)))
				throw Refusal("ARGUMENT_INVALID", a.string(1) + " doesn't cast a spell");
			return answers::none();
		} },
	};
}

magic::Heard Spells::heard()
{
	return {
		.cast = [this](const std::string &player, const std::string &item) {
			m_outbox.post(sidecar::Event::SpellCast, 2, [&](sidecar::mp::Writer &w) {
				w.string(player);
				w.string(item);
			});
		},
		.refused = [this](const std::string &player, const std::string &reason) { m_ui.toast(player, reason, SHOWN); },
	};
}

} // namespace modapi
