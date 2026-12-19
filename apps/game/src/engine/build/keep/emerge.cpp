// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>
// Copyright (C) 2010-2013 kwolekr, Ryan Kwolek <kwolekr@minetest.net>


#include "src/engine/build/keep/emerge_internal.h"
#include "src/engine/runtime/state/map/natural/natural.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/build/make/mapgen_terra.h"

#include <cmath>
#include <iostream>
#include "src/engine/platform/base/config.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/printing.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/log.h"
#include "src/engine/runtime/state/world/environment/serverenvironment.h"
#include "src/engine/runtime/state/world/servermap.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include "src/engine/build/make/legacy/mg_biome.h"
#include "src/engine/build/make/legacy/mg_ore.h"
#include "src/engine/build/make/legacy/mg_decoration.h"
#include "src/engine/build/make/legacy/mg_schematic.h"
#include "src/engine/platform/system/porting.h"
#include "src/engine/platform/system/profiler.h"
#include "src/server/server.h"
#include "src/engine/platform/base/serialization.h"
#include "src/engine/platform/util/data/serialize.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/runtime/state/map/voxel/voxel.h"
#include "library/universe/worlds/gen/terra/terragen/src/base/parallel.h" // Terraverse: background()

namespace {
const std::set<u32> NOTHING_NOTIFIED;
const std::set<std::string> NOONE_NOTIFIED;
} // namespace

EmergeParams::~EmergeParams()
{
	// Delete everything that was cloned on creation of EmergeParams
	delete biomegen;
	delete biomemgr;
	delete oremgr;
	delete decomgr;
	delete schemmgr;
}

EmergeParams::EmergeParams(EmergeManager *parent, const BiomeGen *biomegen,
	const BiomeManager *biomemgr,
	const OreManager *oremgr, const DecorationManager *decomgr,
	const SchematicManager *schemmgr) :
	ndef(parent->ndef),
	enable_mapgen_debug_info(parent->enable_mapgen_debug_info),
	gen_notify_on(parent->gen_notify_on),
	gen_notify_on_deco_ids(&parent->gen_notify_on_deco_ids),
	gen_notify_on_custom(&parent->gen_notify_on_custom),
	biomemgr(biomemgr->clone()), oremgr(oremgr->clone()),
	decomgr(decomgr->clone()), schemmgr(schemmgr->clone())
{
	this->biomegen = biomegen->clone(this->biomemgr);
}

EmergeParams::EmergeParams(const NodeDefManager *ndef, const BiomeGen *biomegen, const BiomeManager *biomemgr,
	const OreManager *oremgr, const DecorationManager *decomgr, const SchematicManager *schemmgr) :
	ndef(ndef),
	enable_mapgen_debug_info(false),
	gen_notify_on(0),
	gen_notify_on_deco_ids(&NOTHING_NOTIFIED),
	gen_notify_on_custom(&NOONE_NOTIFIED),
	biomemgr(biomemgr->clone()), oremgr(oremgr->clone()),
	decomgr(decomgr->clone()), schemmgr(schemmgr->clone())
{
	this->biomegen = biomegen->clone(this->biomemgr);
}

////
//// EmergeManager
////

EmergeManager::EmergeManager(Server *server, MetricsBackend *mb) :
	// (a player's way ahead: 1.5 s on; theirs: within what's sent them, and two
	// blocks more; let go a second after they stop asking)
	focus({ /*lead*/ 1.5f, /*reach*/ (g_settings->getS16("max_block_send_distance") + 2) * (float)MAP_BLOCKSIZE, /*linger*/ 1.0f })
{
	assert(server);
	this->m_server  = server;
	this->ndef      = server->ndef();
	this->biomemgr  = new BiomeManager(server);
	this->oremgr    = new OreManager(server);
	this->decomgr   = new DecorationManager(server);
	this->schemmgr  = new SchematicManager(server);

	// initialized later
	this->mgparams = nullptr;
	this->biomegen = nullptr;

	// Note that accesses to this variable are not synchronized.
	// This is because the *only* thread ever starting or stopping
	// EmergeThreads should be the ServerThread.

	enable_mapgen_debug_info = g_settings->getBool("enable_mapgen_debug_info");

	static_assert(ARRLEN(emergeActionStrs) == ARRLEN(m_completed_emerge_counter),
		"enum size mismatches");
	for (u32 i = 0; i < ARRLEN(m_completed_emerge_counter); i++) {
		std::string help_str("Number of completed emerges with status ");
		help_str.append(emergeActionStrs[i]);
		m_completed_emerge_counter[i] = mb->addCounter(
			"minetest_emerge_completed", help_str,
			{{"status", emergeActionStrs[i]}}
		);
	}

	m_qlimit_total = g_settings->getU32("emergequeue_limit_total");
	m_qlimit_diskonly = g_settings->getU32("emergequeue_limit_diskonly");
	m_qlimit_generate = g_settings->getU32("emergequeue_limit_generate");

	// don't trust user input for something very important like this
	m_qlimit_diskonly = rangelim(m_qlimit_diskonly, 2, 1000000);
	m_qlimit_generate = rangelim(m_qlimit_generate, 1, 1000000);
	m_qlimit_total = std::max(m_qlimit_total, std::max(m_qlimit_diskonly, m_qlimit_generate));
}


EmergeManager::~EmergeManager()
{
	for (u32 i = 0; i != m_threads.size(); i++) {
		EmergeThread *thread = m_threads[i];

		if (m_threads_active) {
			thread->stop();
			thread->signal();
			thread->wait();
		}

		delete thread;

		// Mapgen init might not be finished if there is an error during startup.
		if (m_mapgens.size() > i)
			delete m_mapgens[i];
	}

	delete biomegen;
	delete biomemgr;
	delete oremgr;
	delete decomgr;
	delete schemmgr;
}


BiomeManager *EmergeManager::getWritableBiomeManager()
{
	FATAL_ERROR_IF(!m_mapgens.empty(),
		"Writable managers can only be returned before mapgen init");
	return biomemgr;
}

OreManager *EmergeManager::getWritableOreManager()
{
	FATAL_ERROR_IF(!m_mapgens.empty(),
		"Writable managers can only be returned before mapgen init");
	return oremgr;
}

DecorationManager *EmergeManager::getWritableDecorationManager()
{
	FATAL_ERROR_IF(!m_mapgens.empty(),
		"Writable managers can only be returned before mapgen init");
	return decomgr;
}

SchematicManager *EmergeManager::getWritableSchematicManager()
{
	FATAL_ERROR_IF(!m_mapgens.empty(),
		"Writable managers can only be returned before mapgen init");
	return schemmgr;
}

void EmergeManager::initMap(MapDatabaseAccessor *holder)
{
	FATAL_ERROR_IF(m_db, "Map database already initialized.");
	assert(holder->dbase);
	m_db = holder;
}

void EmergeManager::resetMap()
{
	FATAL_ERROR_IF(m_threads_active, "Threads are still active.");
	m_db = nullptr;
}

void EmergeManager::initMapgens(MapgenParams *params)
{
	FATAL_ERROR_IF(!m_mapgens.empty(), "Mapgen already initialized.");

	mgparams = params;

	infostream << "EmergeManager: initializing for mapgen="
		<< Mapgen::getMapgenName(params->mgtype)
		<< " and chunksize=" << params->chunksize << std::endl;

	/*
	 * Singlenode is currently the only mapgen not affected by the
	 * unfinished slice bug, so allow multiple threads by default.
	 * We do this for the Lua mapgens who benefit from this (since singlenode
	 * itself isn't very useful).
	 * see <https://github.com/luanti-org/luanti/issues/9357>
	 */
	// Terraverse: terra too. Its land is a pure function of the place and it
	// lights and fills only its own block; nothing it plants crosses into a
	// neighbour since the trees went.
	bool multithread = params->mgtype == MAPGEN_SINGLENODE || params->mgtype == MAPGEN_TERRA || params->mgtype == MAPGEN_PLANE;
	initThreads(multithread);

	v3s16 csize = params->chunksize * MAP_BLOCKSIZE;
	biomegen = biomemgr->createBiomeGen(BIOMEGEN_ORIGINAL, params->bparams, csize);

	for (u32 i = 0; i != m_threads.size(); i++) {
		EmergeParams *p = new EmergeParams(this, biomegen,
			biomemgr, oremgr, decomgr, schemmgr);
		m_mapgens.push_back(Mapgen::createMapgen(params->mgtype, params, p));
	}
}

void EmergeManager::initThreads(bool should_multithread)
{
	s16 nthreads = g_settings->getS16("num_emerge_threads");
	if (nthreads <= 0 && should_multithread) {
		u32 concurrency = Thread::getNumberOfProcessors();
		u32 memoryMB = porting::getMemorySizeMB();
		if (memoryMB) {
			// Cap threads according to total RAM with a conservative 1 GB per thread.
			// This is for the sake of Android phones, where many cores & low RAM
			// is not uncommon (e.g. 8C + 3GB).
			concurrency = std::min<u32>(concurrency, std::roundf(memoryMB / 1024.0f));
		}
		// Leave 2 cores for main thread and whatever else.
		nthreads = (concurrency > 2) ? (concurrency - 2) : 1;
		// Testing has shown that more than 4 threads don't become any faster:
		// <https://github.com/luanti-org/luanti/pull/16634>
		// May have to be revisited after emerge code is refactored to be less
		// lock heavy.
#if USE_SHELL
		// Terraverse: a planet's chunks are almost all the generator's own
		// work, not the map's locks: six threads made a place 15% sooner than four
		nthreads = std::min<s16>(8, nthreads);
#else
		nthreads = std::min<s16>(4, nthreads);
#endif
	}
	nthreads = std::max<s16>(1, nthreads);

	FATAL_ERROR_IF(!m_threads.empty(), "Threads already initialized.");
	for (s16 i = 0; i < nthreads; i++)
		m_threads.push_back(new EmergeThread(m_server, i));

	infostream << "EmergeManager: using " << nthreads << " thread(s)" << std::endl;
}

Mapgen *EmergeManager::getCurrentMapgen()
{
	if (!m_threads_active)
		return nullptr;

	for (u32 i = 0; i != m_threads.size(); i++) {
		EmergeThread *t = m_threads[i];
		if (t->isRunning() && t->isCurrentThread())
			return t->m_mapgen;
	}

	return nullptr;
}


void EmergeManager::startThreads()
{
	if (m_threads_active)
		return;

	// Terraverse: active before any starts. A started thread can generate a
	// queued block while the rest start, and its on_generated callbacks find
	// their mapgen by this (getCurrentMapgen): set after, they found none
	m_threads_active = true;

	for (u32 i = 0; i != m_threads.size(); i++)
		m_threads[i]->start();
}


void EmergeManager::stopThreads()
{
	if (!m_threads_active)
		return;

	// Request thread stop in parallel
	for (u32 i = 0; i != m_threads.size(); i++) {
		m_threads[i]->stop();
		m_threads[i]->signal();
	}

	// Then do the waiting for each
	for (u32 i = 0; i != m_threads.size(); i++)
		m_threads[i]->wait();

	m_threads_active = false;
}


bool EmergeManager::enqueueBlockEmerge(
	session_t peer_id,
	v3s16 blockpos,
	bool allow_generate,
	bool ignore_queue_limits)
{
	u16 flags = 0;
	if (allow_generate)
		flags |= BLOCK_EMERGE_ALLOW_GEN;
	if (ignore_queue_limits)
		flags |= BLOCK_EMERGE_FORCE_QUEUE;

	return enqueueBlockEmergeEx(blockpos, peer_id, flags, NULL, NULL);
}


bool EmergeManager::enqueueBlockEmergeEx(
	v3s16 blockpos,
	session_t peer_id,
	u16 flags,
	EmergeCompletionCallback callback,
	void *callback_param)
{
	EmergeThread *thread = NULL;
	bool entry_already_exists = false;

	{
		MutexAutoLock queuelock(m_queue_mutex);

		if (!pushBlockEmergeData(blockpos, peer_id, flags,
				callback, callback_param, &entry_already_exists))
			return false;

		if (entry_already_exists)
			return true;

		thread = getOptimalThread();
		thread->pushBlock(blockpos);
	}

	// Terraverse: any thread takes any queued block (popBlockEmerge): wake them all
	for (EmergeThread *t : m_threads)
		t->signal();

	return true;
}


size_t EmergeManager::getQueueSize()
{
	MutexAutoLock queuelock(m_queue_mutex);
	return m_blocks_enqueued.size();
}

bool EmergeManager::isBlockInQueue(v3s16 pos)
{
	MutexAutoLock queuelock(m_queue_mutex);
	return m_blocks_enqueued.find(pos) != m_blocks_enqueued.end();
}


//
// Mapgen-related helper functions
//


v3s16 EmergeManager::getContainingChunk(v3s16 blockpos, v3s16 chunksize)
{
	v3s16 chunk_offset = -chunksize / 2;

	return getContainerPos(blockpos - chunk_offset, chunksize)
		* chunksize + chunk_offset;
}


int EmergeManager::getSpawnLevelAtPoint(v2s16 p)
{
	if (m_mapgens.empty() || !m_mapgens[0]) {
		errorstream << "EmergeManager: getSpawnLevelAtPoint() called"
			" before mapgen init" << std::endl;
		return 0;
	}

	return m_mapgens[0]->getSpawnLevelAtPoint(p);
}


int EmergeManager::getSpawnLevelAt(int body, double latitude, double longitude)
{
	if (m_mapgens.empty() || !m_mapgens[0] || m_mapgens[0]->getType() != MAPGEN_TERRA)
		throw BaseException("EmergeManager::getSpawnLevelAt: the map generator isn't a planet's (terra)");
	return static_cast<MapgenTerra *>(m_mapgens[0])->spawnLevelAt(body, latitude, longitude);
}

// TODO(hmmmm): Move this to ServerMap
bool EmergeManager::isBlockUnderground(v3s16 blockpos)
{
	// Use a simple heuristic
	return blockpos.Y * (MAP_BLOCKSIZE + 1) <= mgparams->water_level;
}

bool EmergeManager::pushBlockEmergeData(
	v3s16 pos,
	u16 peer_requested,
	u16 flags,
	EmergeCompletionCallback callback,
	void *callback_param,
	bool *entry_already_exists)
{
	u32 &count_peer = m_peer_queue_count[peer_requested];

	// Terraverse: one already queued is asked for again whatever the limits (its
	// time refreshed, so it isn't let go as stale: sprint 141)
	const bool queued = m_blocks_enqueued.count(pos) > 0;
	if (!queued && (flags & BLOCK_EMERGE_FORCE_QUEUE) == 0) {
		if (m_blocks_enqueued.size() >= m_qlimit_total)
			return false;

		if (peer_requested != PEER_ID_INEXISTENT) {
			u32 qlimit_peer = (flags & BLOCK_EMERGE_ALLOW_GEN) ?
				m_qlimit_generate : m_qlimit_diskonly;
			if (count_peer >= qlimit_peer)
				return false;
		} else {
			// limit block enqueue requests for active blocks to 1/2 of total
			if (count_peer * 2 >= m_qlimit_total)
				return false;
		}
	}

	auto findres = m_blocks_enqueued.emplace(pos, BlockEmergeData());

	BlockEmergeData &bedata = findres.first->second;
	*entry_already_exists   = !findres.second;

	if (callback)
		bedata.callbacks.emplace_back(callback, callback_param);

	bedata.asked = porting::getTimeMs();
	if (*entry_already_exists) {
		bedata.flags |= flags;
	} else {
		bedata.flags = flags;
		bedata.peer_requested = peer_requested;

		count_peer++;
	}

	return true;
}


bool EmergeManager::popBlockEmergeData(v3s16 pos, BlockEmergeData *bedata)
{
	auto it = m_blocks_enqueued.find(pos);
	if (it == m_blocks_enqueued.end())
		return false;

	*bedata = it->second;

	auto it2 = m_peer_queue_count.find(bedata->peer_requested);
	if (it2 == m_peer_queue_count.end())
		return false;

	u32 &count_peer = it2->second;

	assert(count_peer != 0);
	count_peer--;

	m_blocks_enqueued.erase(it);

	return true;
}


EmergeThread *EmergeManager::getOptimalThread()
{
	size_t nthreads = m_threads.size();

	FATAL_ERROR_IF(nthreads == 0, "No emerge threads!");

	size_t index = 0;
	size_t nitems_lowest = m_threads[0]->m_block_queue.size();

	for (size_t i = 1; i < nthreads; i++) {
		size_t nitems = m_threads[i]->m_block_queue.size();
		if (nitems < nitems_lowest) {
			index = i;
			nitems_lowest = nitems;
		}
	}

	return m_threads[index];
}

void EmergeManager::reportCompletedEmerge(EmergeAction action)
{
	assert((size_t)action < ARRLEN(m_completed_emerge_counter));
	m_completed_emerge_counter[(int)action]->increment();
}


////
//// EmergeThread
////

EmergeThread::EmergeThread(Server *server, int ethreadid) :
	enable_mapgen_debug_info(false),
	id(ethreadid),
	m_server(server),
	m_map(nullptr),
	m_emerge(nullptr),
	m_mapgen(nullptr),
	m_trans_liquid(nullptr)
{
	m_name = "Emerge-" + itos(ethreadid);
}


void EmergeThread::signal()
{
	m_queue_event.signal();
}


bool EmergeThread::pushBlock(v3s16 pos)
{
	m_block_queue.push_back(pos);
	return true;
}


void EmergeThread::cancelPendingItems()
{
	MutexAutoLock queuelock(m_emerge->m_queue_mutex);

	while (!m_block_queue.empty()) {
		BlockEmergeData bedata;
		v3s16 pos;

		pos = m_block_queue.front();
		m_block_queue.pop_front();

		m_emerge->popBlockEmergeData(pos, &bedata);

		runCompletionCallbacks(pos, EMERGE_CANCELLED, bedata.callbacks);
	}
}


void EmergeThread::runCompletionCallbacks(v3s16 pos, EmergeAction action,
	const EmergeCallbackList &callbacks)
{
	m_emerge->reportCompletedEmerge(action);

	for (size_t i = 0; i != callbacks.size(); i++) {
		EmergeCompletionCallback callback;
		void *param;

		callback = callbacks[i].first;
		param    = callbacks[i].second;

		callback(pos, action, param);
	}
}


bool EmergeThread::popBlockEmerge(v3s16 *pos, BlockEmergeData *bedata)
{
	// Terraverse: the queued block nearest a player's way ahead, from any thread's
	// queue (one ranking for all: no thread idles while another has a backlog), not
	// its own oldest; and what a player asked for that's out of everyone's reach and
	// stale, let go (sprint 141, phase 8: flying, the queue filled with what was behind)
	std::vector<std::pair<v3s16, BlockEmergeData>> dropped;
	bool found = false;
	{
		MutexAutoLock queuelock(m_emerge->m_queue_mutex);
		const Focus::View view = m_emerge->focus.view();
		const u64 now = porting::getTimeMs(), linger = (u64)(view.opts.linger * 1000);
		std::deque<v3s16> *best_in = nullptr;
		size_t best = 0;
		float best_rank = 0;
		for (EmergeThread *thread : m_emerge->m_threads) {
			std::deque<v3s16> &queue = thread->m_block_queue;
			for (size_t k = 0; k < queue.size();) {
				const v3s16 p = queue[k];
				const auto it = m_emerge->m_blocks_enqueued.find(p);
				const bool theirs = it != m_emerge->m_blocks_enqueued.end() &&
						it->second.peer_requested != PEER_ID_INEXISTENT && !(it->second.flags & BLOCK_EMERGE_FORCE_QUEUE);
				if (theirs && now - it->second.asked > linger && view.beyond(p)) {
					dropped.emplace_back(p, BlockEmergeData());
					m_emerge->popBlockEmergeData(p, &dropped.back().second);
					queue.erase(queue.begin() + k);
					if (best_in == &queue && best > k)
						best--;
					continue;
				}
				// (ties to this thread's own, then the oldest)
				const float r = view.rank(p);
				if (!best_in || r < best_rank || (r == best_rank && &queue == &m_block_queue && best_in != &m_block_queue)) {
					best_in = &queue;
					best = k;
					best_rank = r;
				}
				k++;
			}
		}
		if (best_in) {
			*pos = (*best_in)[best];
			best_in->erase(best_in->begin() + best);
			m_emerge->popBlockEmergeData(*pos, bedata);
			found = true;
		}
	}
	for (const auto &d : dropped)
		runCompletionCallbacks(d.first, EMERGE_CANCELLED, d.second.callbacks);
	return found;
}


EmergeAction EmergeThread::getBlockOrStartGen(const v3s16 pos, bool allow_gen,
	 const std::string *from_db, MapBlock **block, BlockMakeData *bmdata)
{
	// create block stream without holding the lock
	auto [is_ptr, version] = m_map->createBlockIStream(from_db);

	Server::EnvAutoLock envlock(m_server);
	//g_profiler->avg("EmergeThread: lock wait time [us]", tt.stop());

	auto block_ok = [] (MapBlock *b) {
		return b && b->isGenerated();
	};

	// 1). Attempt to fetch block from memory
	*block = m_map->getBlockNoCreateNoEx(pos);
	if (*block) {
		if (block_ok(*block)) {
			// if we just read it from the db but the block exists that means
			// someone else was faster. don't touch it to prevent data loss.
			if (from_db)
				verbosestream << "getBlockOrStartGen: block loading raced" << std::endl;
			return EMERGE_FROM_MEMORY;
		}
		// Terraverse: a placeholder a neighbour's making left; not to be made, so whether it's on
		// disk says whether it was ever made (sprint 145)
		if (!allow_gen && !from_db)
			return EMERGE_FROM_DISK;
	} else {
		if (!from_db) {
			// 2). We should attempt loading it
			return EMERGE_FROM_DISK;
		}
		// 2). Second invocation, we have the data
		if (!from_db->empty()) {
			*block = m_map->loadBlock(*is_ptr.get(), pos, version);
			if (block_ok(*block))
				return EMERGE_FROM_DISK;
		}
	}

	// 3). Attempt to start generation
	if (allow_gen && m_map->initBlockMake(pos, bmdata))
		return EMERGE_GENERATED;
	// Terraverse: looked for on disk too, and not there: never made (sprint 145)
	if (!allow_gen && from_db && from_db->empty())
		return EMERGE_UNMADE;

	// All attempts failed; cancel this block emerge
	return EMERGE_CANCELLED;
}


MapBlock *EmergeThread::finishGen(v3s16 pos, BlockMakeData *bmdata,
	std::map<v3s16, MapBlock *> *modified_blocks)
{
	Server::EnvAutoLock envlock(m_server);
	ScopeProfiler sp(g_profiler,
		"EmergeThread: after Mapgen::makeChunk", SPT_AVG);

	/*
		Perform post-processing on blocks (invalidate lighting, queue liquid
		transforms, etc.) to finish block make
	*/
	m_map->finishBlockMake(bmdata, modified_blocks, m_server->m_world.env.get());
	// Terraverse: each of the chunk's blocks as the generator made it, before anything else
	// touches it (sprint 145: what a client making the land must match)
	for (s16 z = bmdata->blockpos_min.Z; z <= bmdata->blockpos_max.Z; z++)
	for (s16 y = bmdata->blockpos_min.Y; y <= bmdata->blockpos_max.Y; y++)
	for (s16 x = bmdata->blockpos_min.X; x <= bmdata->blockpos_max.X; x++)
		if (MapBlock *made = m_map->getBlockNoCreateNoEx(v3s16(x, y, z)))
			made->natural = natural::hashOf(natural::bytesOf(*made, SER_FMT_VER_HIGHEST_WRITE));

	MapBlock *block = m_map->getBlockNoCreateNoEx(pos);
	if (!block) {
		errorstream << "EmergeThread::finishGen: Couldn't grab block we "
			"just generated: " << pos << std::endl;
		return NULL;
	}

	v3s16 minp = bmdata->blockpos_min * MAP_BLOCKSIZE;
	v3s16 maxp = bmdata->blockpos_max * MAP_BLOCKSIZE +
				 v3s16(1,1,1) * (MAP_BLOCKSIZE - 1);

	// Ignore map edit events, they will not need to be sent
	// to anyone because the block hasn't been sent yet.
	MapEditEventAreaIgnorer ign(
		&m_server->m_ignore_map_edit_events_area,
		VoxelArea(minp, maxp));

	EMERGE_DBG_OUT("ended up with: " << analyze_block(block));

	/*
		Clear mapgen state
	*/
	assert(!m_mapgen->generating);
	m_mapgen->gennotify.clearEvents();
	m_mapgen->vm = nullptr;

	return block;
}


void *EmergeThread::run()
{
	BEGIN_DEBUG_EXCEPTION_HANDLER

	v3s16 pos;
	std::map<v3s16, MapBlock*> modified_blocks;
	std::string databuf;

	terragen::background(); // Terraverse: the frame's thread first
	m_map    = &m_server->m_world.env->getServerMap();
	m_emerge = m_server->getEmergeManager();
	m_mapgen = m_emerge->m_mapgens[id];
	enable_mapgen_debug_info = m_emerge->enable_mapgen_debug_info;

	try {
	while (!stopRequested()) {
		BlockEmergeData bedata;
		BlockMakeData bmdata;
		EmergeAction action;
		MapBlock *block = nullptr;

		porting::TriggerMemoryTrim();

		if (!popBlockEmerge(&pos, &bedata)) {
			m_queue_event.wait();
			continue;
		}

		g_profiler->add(m_name + ": processed [#]", 1);

		if (blockpos_over_max_limit(pos))
			continue;

		bool allow_gen = bedata.flags & BLOCK_EMERGE_ALLOW_GEN;
		EMERGE_DBG_OUT("pos=" << pos << " allow_gen=" << allow_gen);

		action = getBlockOrStartGen(pos, allow_gen, nullptr, &block, &bmdata);

		/* Try to load it */
		if (action == EMERGE_FROM_DISK) {
			auto &m_db = *m_emerge->m_db;
			{
				ScopeProfiler sp(g_profiler, "EmergeThread: load block - async (sum)");
				MutexAutoLock dblock(m_db.mutex);
				// Note: this can throw an exception, but there isn't really
				// a good, safe way to handle it.
				m_db.loadBlock(pos, databuf);
			}
			// actually load it, then decide again
			action = getBlockOrStartGen(pos, allow_gen, &databuf, &block, &bmdata);
			databuf.clear();
		}

		/* Generate it */
		if (action == EMERGE_GENERATED) {
			bool error = false;
			m_trans_liquid = &bmdata.transforming_liquid;

			{
				ScopeProfiler sp(g_profiler,
					"EmergeThread: Mapgen::makeChunk", SPT_AVG);

				m_mapgen->makeChunk(&bmdata);
			}
			// Terraverse: the wet shore it made, for the server to fill (sprint 119)
			m_server->queueShore(mapgenShore(*m_mapgen));

			if (!error)
				block = finishGen(pos, &bmdata, &modified_blocks);
			else
				m_map->cancelBlockMake(&bmdata);
			if (!block || error)
				action = EMERGE_ERRORED;

			m_trans_liquid = nullptr;
		}

		runCompletionCallbacks(pos, action, bedata.callbacks);

		if (block)
			modified_blocks[pos] = block;

		if (!modified_blocks.empty()) {
			MapEditEvent event;
			event.type = MEET_OTHER;
			event.setModifiedBlocks(modified_blocks);
			Server::EnvAutoLock envlock(m_server);
			m_map->dispatchEvent(event);
		}
		modified_blocks.clear();
	}
	} catch (VersionMismatchException &e) {
		std::ostringstream err;
		err << "World data version mismatch in MapBlock " << pos << std::endl
			<< "----" << std::endl
			<< "\"" << e.what() << "\"" << std::endl
			<< "See debug.txt." << std::endl
			<< "World probably saved by a newer version of " PROJECT_NAME_C "."
			<< std::endl;
		m_server->setAsyncFatalError(err.str());
	} catch (SerializationError &e) {
		std::ostringstream err;
		err << "Invalid data in MapBlock " << pos << std::endl
			<< "----" << std::endl
			<< "\"" << e.what() << "\"" << std::endl
			<< "See debug.txt." << std::endl
			<< "This can be ignored using the `ignore_world_load_errors` setting. "
			<< "But it will also destroy stuff in the affected MapBlocks, do not use."
			<< std::endl;
		m_server->setAsyncFatalError(err.str());
	}

	cancelPendingItems();

	END_DEBUG_EXCEPTION_HANDLER
	return NULL;
}
