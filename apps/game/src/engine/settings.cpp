// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/engine/settings.h"

#include "src/engine/platform/settings/settings.h"

namespace engine {

WorldSettings worldSettings(const Settings &s)
{
	WorldSettings w;
	w.making = {
		.threads = s.getS16("num_emerge_threads"),
		.queue_total = s.getU32("emergequeue_limit_total"),
		.queue_diskonly = s.getU32("emergequeue_limit_diskonly"),
		.queue_generate = s.getU32("emergequeue_limit_generate"),
		.debug_info = s.getBool("enable_mapgen_debug_info"),
		.send_distance = s.getS16("max_block_send_distance"),
		.atlas_debug = s.getBool("planet_atlas_debug"),
	};
	w.keeping = {
		.sqlite_synchronous = s.getU16("sqlite_synchronous"),
		.compression = s.getS16("map_compression_level_disk"),
		.ignore_load_errors = s.getBool("ignore_world_load_errors"),
		.objects_per_block = s.getU16("max_objects_per_block"),
		.liquid_loop_max = s.getS32("liquid_loop_max"),
		.liquid_queue_purge = s.getU16("liquid_queue_purge_time"),
		.liquids_every = s.getFloat("liquid_update"),
		.unload_after = s.getFloat("server_unload_unused_data_timeout"),
	};
	w.active = {
		.abm_interval = s.getFloat("abm_interval"),
		.abm_budget = s.getFloat("abm_time_budget"),
		.block_mgmt_interval = s.getFloat("active_block_mgmt_interval"),
		.block_range = s.getS16("active_block_range"),
		.object_send_range = s.getS16("active_object_send_range_blocks"),
		.clearobjects_extra = s.getS32("max_clearobjects_extra_loaded_blocks"),
		.nodetimer_interval = s.getFloat("nodetimer_interval"),
		.step = s.getFloat("dedicated_server_step"),
		.start_time = s.getU32("world_start_time"),
	};
	std::optional<v3f> spawn;
	s.getV3FNoEx("static_spawnpoint", spawn);
	w.rules = {
		.creative = s.getBool("creative_mode"),
		.damage = s.getBool("enable_damage"),
		.pvp = s.getBool("enable_pvp"),
		.item_ttl = s.getFloat("item_entity_ttl"),
		.spawn = spawn,
	};
	w.bodies = {
		.gravity = s.getFloat("movement_gravity"),
		.acceleration = s.getFloat("movement_acceleration_default"),
		.acceleration_air = s.getFloat("movement_acceleration_air"),
		.acceleration_fast = s.getFloat("movement_acceleration_fast"),
		.walk = s.getFloat("movement_speed_walk"),
		.crouch = s.getFloat("movement_speed_crouch"),
		.fast = s.getFloat("movement_speed_fast"),
		.climb = s.getFloat("movement_speed_climb"),
		.jump = s.getFloat("movement_speed_jump"),
		.liquid_fluidity = s.getFloat("movement_liquid_fluidity"),
		.liquid_fluidity_smooth = s.getFloat("movement_liquid_fluidity_smooth"),
		.liquid_sink = s.getFloat("movement_liquid_sink"),
		.anticheat = s.getFlagStr("anticheat_flags", flagdesc_anticheat, nullptr),
		.anticheat_tolerance = s.getFloat("anticheat_movement_tolerance"),
		.chat_per_10s = s.getFloat("chat_message_limit_per_10sec"),
		.chat_kick = s.getU16("chat_message_limit_trigger_kick"),
	};
	return w;
}

} // namespace engine
