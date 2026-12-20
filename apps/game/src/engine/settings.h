// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

// A world's settings (.agents/planning/arc-testing.md, sprint B): every one the engine's world reads, as plain
// data, each defaulted to what the game ships (platform/settings/defaultsettings.cpp). The host reads them once
// from its settings, after the world's and the game's are over its own (worldSettings); a test writes the few it
// cares about. The engine never reads g_settings for these.
#pragma once

#include "library/platform/base/irr_v3d.h"
#include "library/universe/entities/movement/movement.h"
#include "src/engine/runtime/state/world/objects/anticheat.h"
#include <optional>

class Settings;

namespace engine {

struct WorldSettings
{
	// Making the map: emerge's threads and queues.
	struct Making
	{
		s16 threads = 0;              // num_emerge_threads: 0 picks by the machine's cores
		u32 queue_total = 1200;       // emergequeue_limit_total
		u32 queue_diskonly = 150;     // emergequeue_limit_diskonly
		u32 queue_generate = 150;     // emergequeue_limit_generate
		bool debug_info = false;      // enable_mapgen_debug_info
		s16 send_distance = 13;       // max_block_send_distance, blocks: how far ahead players are made for
		bool atlas_debug = false;     // planet_atlas_debug
	} making;

	// Keeping the map: its database, blocks, liquids, unloading.
	struct Keeping
	{
		u16 sqlite_synchronous = 2;          // sqlite_synchronous
		s16 compression = -1;                // map_compression_level_disk
		bool ignore_load_errors = false;     // ignore_world_load_errors
		u16 objects_per_block = 256;         // max_objects_per_block
		s32 liquid_loop_max = 100000;        // liquid_loop_max
		u16 liquid_queue_purge = 0;          // liquid_queue_purge_time, s
		float liquids_every = 1.0f;          // liquid_update, s
		float unload_after = 29;             // server_unload_unused_data_timeout, s
	} keeping;

	// The environment: what's active, and how often its timers run.
	struct Active
	{
		float abm_interval = 1.0f;               // abm_interval, s
		float abm_budget = 0.2f;                 // abm_time_budget, of a step
		float block_mgmt_interval = 2.0f;        // active_block_mgmt_interval, s
		s16 block_range = 4;                     // active_block_range, blocks
		s16 object_send_range = 8;               // active_object_send_range_blocks, blocks
		s32 clearobjects_extra = 4096;           // max_clearobjects_extra_loaded_blocks
		float nodetimer_interval = 0.2f;         // nodetimer_interval, s
		float step = 0.09f;                      // dedicated_server_step, s
		u32 start_time = 6125;                   // world_start_time, of 24000
	} active;

	// The world's rules, as its settings say them.
	struct Rules
	{
		bool creative = false;               // creative_mode
		bool damage = true;                  // enable_damage
		bool pvp = true;                     // enable_pvp
		float item_ttl = 900;                // item_entity_ttl, s: a dropped item's life
		std::optional<v3f> spawn;            // static_spawnpoint, nodes: where every player starts, if fixed
	} rules;

	// Players' bodies: how they move, and what's taken as cheating.
	struct Bodies
	{
		float gravity = 9.81f;                   // movement_gravity
		float acceleration = 3;                  // movement_acceleration_default
		float acceleration_air = 2;              // movement_acceleration_air
		float acceleration_fast = 10;            // movement_acceleration_fast
		float walk = movement::JOG;              // movement_speed_walk
		float crouch = 1.35f;                    // movement_speed_crouch
		float fast = 20;                         // movement_speed_fast
		float climb = 3;                         // movement_speed_climb
		float jump = 6.5f;                       // movement_speed_jump
		float liquid_fluidity = 1;               // movement_liquid_fluidity
		float liquid_fluidity_smooth = 0.5f;     // movement_liquid_fluidity_smooth
		float liquid_sink = 10;                  // movement_liquid_sink
		u32 anticheat = AC_DIGGING | AC_INTERACTION | AC_MOVEMENT; // anticheat_flags
		float anticheat_tolerance = 1.0f;        // anticheat_movement_tolerance
		float chat_per_10s = 8.0f;               // chat_message_limit_per_10sec
		u16 chat_kick = 50;                      // chat_message_limit_trigger_kick
	} bodies;
};

// A world's settings as `s` has them (the host's, the world's and the game's over its own): the seam where
// they're read, once.
WorldSettings worldSettings(const Settings &s);

} // namespace engine
