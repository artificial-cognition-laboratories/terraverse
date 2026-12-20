// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 kwolekr, Ryan Kwolek <kwolekr@minetest.net>

#pragma once

#include <map>
#include "library/universe/form/shape/shape.h"
#include "library/universe/worlds/sim/flora/sprig/sprig.h"
#include "library/universe/worlds/sim/flora/sward/sward.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include <mutex>
#include "src/engine/platform/network/networkprotocol.h"
#include "library/platform/base/irr_v3d.h"
#include "src/engine/platform/util/timing/metricsbackend.h"
#include "src/engine/build/make/mapgen.h" // for MapgenParams
#include "src/engine/runtime/state/map/map.h"
#include "src/engine/build/keep/focus.h"

#define BLOCK_EMERGE_ALLOW_GEN   (1 << 0)
#define BLOCK_EMERGE_FORCE_QUEUE (1 << 1)

#define EMERGE_DBG_OUT(x) {                            \
	if (enable_mapgen_debug_info)                      \
		infostream << "EmergeThread: " x << std::endl; \
}

class EmergeManager;
class EmergeThread;
class NodeDefManager;
class MapSettingsManager;
class BiomeManager;
class OreManager;
class DecorationManager;
class SchematicManager;
class IGameDef;
namespace engine { struct World; }
struct MapDatabaseAccessor;

// Structure containing inputs/outputs for chunk generation
struct BlockMakeData {
	MMVManip *vmanip = nullptr;
	// Global map seed
	u64 seed = 0;
	v3s16 blockpos_min;
	v3s16 blockpos_max;
	UniqueQueue<v3s16> transforming_liquid;
	const NodeDefManager *nodedef = nullptr;
	// Terraverse: the cut shapes of nodes the generator placed (plants), set once they're in the map
	std::map<v3s16, shape::Shape> shapes;
	// Terraverse: the small plants it planted, by their foot (a core:growth it placed)
	std::map<v3s16, sprig::Sprig> sprigs;
	// Terraverse: where its natural ground stands in each column's top block (sprint 128: ground::Rises)
	std::vector<std::pair<v3s16, int>> rises;
	// Terraverse: the grass on its ground, by the ground node (sprint 170: sward::Swards)
	std::map<v3s16, sward::Sward> swards;
	// Terraverse: the plants on its ground's quarter grid, by the ground node (sprint 171: plot::Plots)
	std::map<v3s16, plot::Plot> plots;

	BlockMakeData() = default;

	~BlockMakeData() { delete vmanip; }
};

// Result from processing an item on the emerge queue
enum EmergeAction {
	EMERGE_CANCELLED,
	EMERGE_ERRORED,
	EMERGE_FROM_MEMORY,
	EMERGE_FROM_DISK,
	EMERGE_GENERATED,
	EMERGE_UNMADE, // Terraverse: asked not to generate it, and it's never been made (sprint 145)
};

constexpr const char *emergeActionStrs[] = {
	"cancelled",
	"errored",
	"from_memory",
	"from_disk",
	"generated",
	"unmade",
};

// Callback
typedef void (*EmergeCompletionCallback)(
	v3s16 blockpos, EmergeAction action, void *param);

typedef std::vector<
	std::pair<
		EmergeCompletionCallback,
		void *
	>
> EmergeCallbackList;

struct BlockEmergeData {
	u16 peer_requested;
	u16 flags;
	EmergeCallbackList callbacks;
	u64 asked = 0; // Terraverse: when last asked for, ms (Focus: one let go when stale)
};

class EmergeParams {
	friend class EmergeManager;
public:
	EmergeParams() = delete;
	~EmergeParams();
	DISABLE_CLASS_COPY(EmergeParams);

	const NodeDefManager *ndef; // shared
	bool enable_mapgen_debug_info;

	u32 gen_notify_on;
	const std::set<u32> *gen_notify_on_deco_ids; // shared
	const std::set<std::string> *gen_notify_on_custom; // shared

	BiomeGen *biomegen;
	BiomeManager *biomemgr;
	OreManager *oremgr;
	DecorationManager *decomgr;
	SchematicManager *schemmgr;

	inline GenerateNotifier createNotifier() const {
		return GenerateNotifier(gen_notify_on, gen_notify_on_deco_ids,
			gen_notify_on_custom);
	}

	// Terraverse: standing alone, a client's land maker's (generate/maker): its own copies of
	// each, nothing notified
	EmergeParams(const NodeDefManager *ndef, const BiomeGen *biomegen, const BiomeManager *biomemgr,
		const OreManager *oremgr, const DecorationManager *decomgr, const SchematicManager *schemmgr);

private:
	EmergeParams(EmergeManager *parent, const BiomeGen *biomegen,
		const BiomeManager *biomemgr,
		const OreManager *oremgr, const DecorationManager *decomgr,
		const SchematicManager *schemmgr);
};

class EmergeManager {
	/* The mod API needs unchecked access to allow:
	 * - using decomgr or oremgr to place decos/ores
	 * - using schemmgr to load and place schematics
	 */
public:
	const NodeDefManager *ndef;
	bool enable_mapgen_debug_info;

	// Generation Notify
	u32 gen_notify_on = 0;
	std::set<u32> gen_notify_on_deco_ids;
	std::set<std::string> gen_notify_on_custom;

	// Parameters passed to mapgens owned by ServerMap
	// TODO(hmmmm): Remove this after mapgen helper methods using them
	// are moved to ServerMap
	MapgenParams *mgparams;

	// Hackish workaround:
	// For now, EmergeManager must hold onto a ptr to the Map's setting manager
	// since the Map can only be accessed through the Environment, and the
	// Environment is not created until after script initialization.
	MapSettingsManager *map_settings_mgr;

	// Methods
	EmergeManager(engine::World &world, IGameDef *gamedef, MetricsBackend *mb);
	~EmergeManager();
	DISABLE_CLASS_COPY(EmergeManager);

	const BiomeGen *getBiomeGen() const { return biomegen; }

	// no usage restrictions
	const BiomeManager *getBiomeManager() const { return biomemgr; }
	const OreManager *getOreManager() const { return oremgr; }
	const DecorationManager *getDecorationManager() const { return decomgr; }
	const SchematicManager *getSchematicManager() const { return schemmgr; }
	// only usable before mapgen init
	BiomeManager *getWritableBiomeManager();
	OreManager *getWritableOreManager();
	DecorationManager *getWritableDecorationManager();
	SchematicManager *getWritableSchematicManager();

	void initMapgens(MapgenParams *mgparams);
	/// @param holder non-owned reference that must stay alive
	void initMap(MapDatabaseAccessor *holder);
	/// resets the reference
	void resetMap();

	void startThreads();
	void stopThreads();

	bool enqueueBlockEmerge(
		session_t peer_id,
		v3s16 blockpos,
		bool allow_generate,
		bool ignore_queue_limits=false);

	bool enqueueBlockEmergeEx(
		v3s16 blockpos,
		session_t peer_id,
		u16 flags,
		EmergeCompletionCallback callback,
		void *callback_param);

	size_t getQueueSize();
	bool isBlockInQueue(v3s16 pos);

	Mapgen *getCurrentMapgen();

	// Mapgen helpers methods
	int getSpawnLevelAtPoint(v2s16 p);
	// Terraverse: MapgenTerra::spawnLevelAt (throws for another mapgen)
	int getSpawnLevelAt(int body, double latitude, double longitude);
	bool isBlockUnderground(v3s16 blockpos);

	/// @return min edge of chunk in block units
	static v3s16 getContainingChunk(v3s16 blockpos, v3s16 chunksize);

	// Terraverse: how many emerges have ended so (EMERGE_GENERATED: chunks made), for probes
	double completed(EmergeAction action) const { return m_completed_emerge_counter[(int)action]->get(); }

private:
	engine::World &m_world; // the world whose map it makes (before focus, which is built after it)

public:
	// Terraverse: where the players are and are going, which orders the queue (sprint 141)
	Focus focus;

private:
	void initThreads(bool should_multithread);

	std::vector<Mapgen *> m_mapgens;
	std::vector<EmergeThread *> m_threads;
	bool m_threads_active = false;

	// The map database
	MapDatabaseAccessor *m_db = nullptr;

	std::mutex m_queue_mutex;
	std::map<v3s16, BlockEmergeData> m_blocks_enqueued;
	std::unordered_map<u16, u32> m_peer_queue_count;

	u32 m_qlimit_total;
	u32 m_qlimit_diskonly;
	u32 m_qlimit_generate;

	// Emerge metrics
	MetricCounterPtr m_completed_emerge_counter[ARRLEN(emergeActionStrs)];

	// Managers of various map generation-related components
	// Note that each Mapgen gets a copy(!) of these to work with
	BiomeGen *biomegen;
	BiomeManager *biomemgr;
	OreManager *oremgr;
	DecorationManager *decomgr;
	SchematicManager *schemmgr;

	// Requires m_queue_mutex held
	EmergeThread *getOptimalThread();

	bool pushBlockEmergeData(
		v3s16 pos,
		u16 peer_requested,
		u16 flags,
		EmergeCompletionCallback callback,
		void *callback_param,
		bool *entry_already_exists);

	bool popBlockEmergeData(v3s16 pos, BlockEmergeData *bedata);

	void reportCompletedEmerge(EmergeAction action);

	friend class EmergeThread;
};
