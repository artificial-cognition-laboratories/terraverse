#include "src/server/runtime/mods/modapi/modapi.h"

#include "src/server/server.h"

namespace modapi {

ModApi::ModApi(Opts o) :
	outbox(),
	clock({ .server = o.server }),
	game({ .server = o.server }),
	players({ .server = o.server, .outbox = outbox }),
	store({ .world = o.server.getWorldPath() }),
	time({ .clock = clock, .now = o.now }),
	worlds({ .server = o.server, .clock = clock }),
	blocks({ .server = o.server, .outbox = outbox }),
	catalogue({ .server = o.server }),
	bodies({ .server = o.server, .outbox = outbox, .blocks = blocks }),
	matter({ .server = o.server, .blocks = blocks }),
	structures({ .server = o.server, .blocks = blocks }),
	ui({ .server = o.server }),
	panels({ .server = o.server, .outbox = outbox }),
	keys({ .server = o.server, .outbox = outbox }),
	prompts({ .server = o.server, .outbox = outbox, .blocks = blocks }),
	deaths({ .server = o.server }),
	spells({ .server = o.server, .outbox = outbox, .ui = ui }),
	effects({ .server = o.server, .blocks = blocks }),
	stats({ .server = o.server }),
	worn({ .server = o.server, .outbox = outbox }),
	drinks({ .server = o.server, .outbox = outbox }),
	cameras({ .server = o.server, .outbox = outbox }),
	handlers({ outbox.calls(), game.calls(), players.calls(), store.calls(), time.calls(), worlds.calls(), blocks.calls(), catalogue.calls(), bodies.calls(), matter.calls(), structures.calls(), ui.calls(), panels.calls(), keys.calls(), prompts.calls(), deaths.calls(), spells.calls(), effects.calls(), stats.calls(), worn.calls(), cameras.calls() })
{}

void ModApi::fresh()
{
	ui.reset();
	panels.reset();
	keys.reset();
	prompts.reset();
	bodies.reset();
	deaths.reset();
	effects.reset();
	stats.reset();
	cameras.reset();
}

} // namespace modapi
