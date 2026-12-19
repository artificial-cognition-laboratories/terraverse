// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

class Settings;
struct GameParams;

namespace server {

// `terraverse --server`: the world served till it's stopped (or, asked, its database migrated or
// recompressed instead). The process's exit code: 0, sidecar::EXIT_RESTART when its mods changed
// and it should be started again, 1 when it failed (said in the log).
int runDedicated(const GameParams &game_params, const Settings &cmd_args);

} // namespace server
