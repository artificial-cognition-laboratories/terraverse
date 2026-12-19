// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "src/engine/platform/base/config.h"
#include <csignal>
#include <string>

#if !IS_CLIENT_BUILD
#error Do not include in server builds
#endif

class InputHandler;
class RenderingEngine;
struct GameErrorData;
struct GameStartData;

struct Jitter {
	f32 max, min, avg, counter, max_sample, min_sample, max_fraction;
};

struct RunStats {
	u64 drawtime; // (us)

	Jitter dtime_jitter, busy_time_jitter;
};

struct CameraOrientation {
	f32 camera_yaw;    // "right/left"
	f32 camera_pitch;  // "up/down"
};

#define GAME_FALLBACK_TIMEOUT 1.8f
#define GAME_CONNECTION_TIMEOUT 10.0f
// Terraverse: how long a friend's world gets to answer directly before the relay is tried
#define GAME_RELAY_TIMEOUT 3.5f

// Terraverse: the game's own server stopped because its mods' content changed (src/sidecar):
// whoever started the game starts it again (main returns sidecar::EXIT_RESTART)
extern bool g_game_restart_for_mods;

namespace figure { class Library; }

void the_game(volatile std::sig_atomic_t *kill,
		InputHandler *input,
		RenderingEngine *rendering_engine,
		GameStartData &start_data,
		GameErrorData &errordata,
		const figure::Library &motion); // the moves its figures play
