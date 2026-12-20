// Terraverse: the checks' small probes (sprint 119: were Lua mods). See probe.h.
#include "tests/probe/probe.h"

#include "src/server/server.h"
#include "src/server/runtime/console/command_book.h"
#include "src/engine/runtime/state/terra.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include <algorithm>
#include <memory>

namespace probe {

// apps/game/tests/checks/mods/check.sh: the fixture's /check typed at the console, once before the
// sidecar is crashed and once after it restarts: its commands must answer both times. Then
// /check_skip, which moves the universe on an hour, and /check_pause, which pauses and steps it.
void mods(Context &c)
{
	const auto typed = [&c](const std::string &param) {
		const std::string reply = c.server()->commands().run("", nullptr, "check " + param);
		c.say("PROBE /check " + param + " → " + reply);
	};
	c.after(1, [typed] {
		typed("41 words after it");
		typed("x y");
	});
	c.after(5, [typed] { typed("1 again"); });
	c.after(6, [&c] {
		const std::string reply = c.server()->commands().run("", nullptr, "check_skip");
		c.say("PROBE /check_skip → " + reply);
	});
	c.after(6.5, [&c] {
		const std::string reply = c.server()->commands().run("", nullptr, "check_pause");
		c.say("PROBE /check_pause → " + reply);
	});
	c.after(6.8, [&c] {
		const std::string reply = c.server()->commands().run("", nullptr, "check_blocks");
		c.say("PROBE /check_blocks → " + reply);
	});
	c.after(7.8, [&c] {
		const std::string reply = c.server()->commands().run("", nullptr, "check_copy");
		c.say("PROBE /check_copy → " + reply);
	});
	c.after(7.6, [&c] {
		const std::string reply = c.server()->commands().run("", nullptr, "check_matter");
		c.say("PROBE /check_matter → " + reply);
	});
	c.after(7.4, [&c] {
		const std::string reply = c.server()->commands().run("", nullptr, "check_prompt");
		c.say("PROBE /check_prompt → " + reply);
	});
	c.after(7.2, [&c] {
		const std::string reply = c.server()->commands().run("", nullptr, "check_bodies");
		c.say("PROBE /check_bodies → " + reply);
	});

}

} // namespace probe
