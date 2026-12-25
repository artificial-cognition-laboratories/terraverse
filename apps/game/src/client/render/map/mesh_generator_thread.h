// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013, 2017 celeron55, Perttu Ahola <celeron55@gmail.com>

#pragma once

#include "src/client/render/map/mesh_asks.h"
#include <atomic>

#include "src/engine/runtime/state/map/block/mapnode.h"
#include "library/universe/form/shape/shape.h"
#include "library/universe/worlds/sim/flora/plot/plot.h"
#include <ctime>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include "library/platform/base/irrlichttypes_bloated.h"
#include "src/engine/platform/threading/mutex_auto_lock.h"
#include "src/engine/platform/util/data/thread.h"
#include <vector>
#include <memory>
#include "src/client/render/map/detail/rings.h"
#include <condition_variable>
#include <deque>
#include <thread>

class Map;
namespace planet { class Atlas; }
class MapBlock;
class MapBlockMesh;
struct MeshMakeData;
struct MeshUpdateResult;
class Client;

namespace crops { class Crops; }

struct QueuedMeshUpdate
{
	v3s16 p = v3s16(-1337, -1337, -1337);
	std::vector<v3s16> ack_list;
	int crack_level = -1;
	v3s16 crack_pos;
	MeshMakeData *data = nullptr; // This is generated in MeshUpdateQueue::pop()
	std::vector<MapBlock*> map_blocks;
	// Terraverse: on a planet, the nodes round the mesh that are past its
	// face's edge, as seen from it (Map::getNodeSeen): written over what the
	// net has there (the seam) before meshing, so the next face's blocks
	// meet this one's.
	std::vector<std::pair<v3s16, MapNode>> halo;
	const planet::Atlas *atlas = nullptr; // Terraverse: the map's, if it's one
	// Terraverse, an atlas: the blocks the halo read over a seam (present
	// or not): when one arrives, this mesh is made again
	std::vector<v3s16> read;
	// Terraverse, an atlas: what each cut cell of the mesh (planet::Atlas::cut)
	// shows across each of its cut faces: the node there, or, where a face
	// lies over several kinds, air lit as the air across is (so it's drawn)
	std::vector<std::pair<v3s16, std::vector<MapNode>>> cuts;
	// Terraverse: the cut nodes of the blocks read, each block's held as it was (its node 0, absolute): taken on the
	// main thread, which changes them, and read on the mesh's
	std::vector<std::pair<v3s16, std::shared_ptr<const shape::Shapes::Map>>> shapes;
	std::vector<std::pair<v3s16, s8>> rises; // (ground::Rises)
	// Terraverse: the quarter grid's plants of the blocks read, by their ground node (absolute), taken on the main
	// thread as the shapes are; the table they're drawn by, and when (game minutes: crops::Crops::now)
	std::vector<std::pair<v3s16, plot::Plot>> plots;
	std::shared_ptr<const crops::Crops> crops;
	u32 now = 0;
	u16 epoch = U16_MAX;
	bool urgent = false;
	// Terraverse: when it was first queued, last asked for (the map read: an edit before it is in it) and taken by a
	// worker (trace::now): how long an edit waits to be seen (client/world/blocks/edit_latency.h)
	u64 queued = 0, asked = 0, popped = 0;

	QueuedMeshUpdate() = default;
	~QueuedMeshUpdate();

	/**
	 * Get blocks needed for this mesh update from the map.
	 * Blocks that were already loaded are skipped.
	 * @param map Map
	 * @param cell_size mesh grid cell size
	 */
	void retrieveBlocks(Map *map, u16 cell_size);
	// Terraverse: the blocks' plots, read again (main thread)
	void readPlots();
	// The mesh's nodes, from what retrieveBlocks took (any thread).
	void fill(MeshMakeData *data) const;
	/**
	 * Drop block references.
	 * @note not done by destructor, since this is only safe on main thread
	 */
	void dropBlocks();
	/**
	 * Check if the blocks that would comprise the mesh are all air, so the
	 * update can be skipped entirely.
	 * @param cell_size mesh grid cell size
	 * @return (true = all air)
	 */
	bool checkSkip(u16 cell_size);
};

/*
	A thread-safe queue of mesh update tasks and a cache of MapBlock data
*/
class MeshUpdateQueue
{
public:
	MeshUpdateQueue(Client *client);

	~MeshUpdateQueue();

	/**
	 * Caches the block at p and its neighbors (if needed) and queues a mesh
	 * update for the block p.
	 * @param map Map
	 * @param p block position
	 * @param ack_to_server Should be acked to server when done?
	 * @param urgent High-priority?
	 * @param from_neighbor was this update only necessary due to a neighbor change?
	 */
	bool addBlock(Map *map, v3s16 p, bool ack_to_server, bool urgent, bool from_neighbor);

	/**
	 * Re-queues a block that was already finished.
	 */
	void reAddBlock(MeshUpdateResult &r);

	// Update internal epoch counter
	void setEpoch(u16 epoch) {
		MutexAutoLock lock(m_mutex);
		m_epoch = epoch;
	}

	// Returned pointer must be deleted
	// Returns NULL if queue is empty
	QueuedMeshUpdate *pop();

	// Marks a position as finished, unblocking the next update
	void done(v3s16 pos);

	// Terraverse: whether block p's mesh is on its way (queued, being made, or its geometry being found): a mesh
	// still to come reads its neighbours as they are, so one arriving needn't ask it again
	bool coming(v3s16 p);

	size_t size()
	{
		MutexAutoLock lock(m_mutex);
		return m_queue.size();
	}

	/// @param finish if true, also clears updates that need to be acked to the server
	void clear(bool finish);

	// Terraverse, an atlas: the meshes that read a block over a seam
	std::vector<v3s16> readersOf(v3s16 block);
	// Terraverse, an atlas: the blocks whose geometry (Atlas::prepare) was
	// found since, queued now as they were asked (main thread, each frame)
	void takePrepared(Map *map);

private:
	// Terraverse: how many taken since one that wasn't urgent was let through (pop)
	unsigned m_urgent_run = 0;
	static constexpr unsigned URGENT_RUN = 3;
	/*
		Terraverse, an atlas: what a block's mesh reads of the atlas, found
		on a thread of its own the first time (at a seam it takes a
		millisecond or two; the main thread would stutter near the poles).
		A block asked for before it's found waits here, then is queued.
	*/
	class Preparer
	{
	public:
		explicit Preparer(const planet::Atlas &atlas);
		~Preparer();
		void ask(v3s16 block);
		std::vector<v3s16> take(); // found since last asked
	private:
		void run();
		const planet::Atlas &m_atlas;
		std::mutex m_lock;
		std::condition_variable m_wake;
		std::deque<v3s16> m_asked;
		std::vector<v3s16> m_found;
		bool m_stop = false;
		std::thread m_thread; // last: started once the rest exists
	};
	struct Waiting
	{
		bool ack, urgent, neighbor;
	};
	std::unique_ptr<Preparer> m_preparer;
	std::unordered_map<v3s16, Waiting> m_waiting; // by block, main thread only

	Client *m_client;
	std::unordered_map<v3s16, std::unordered_set<v3s16>> m_readers; // Terraverse: block → meshes that read it
	std::vector<QueuedMeshUpdate *> m_queue;
	std::unordered_map<v3s16, QueuedMeshUpdate *> m_queued; // Terraverse: m_queue's by position (looking through it, each ask, was O(n))
	std::unordered_set<v3s16> m_urgents;
	std::unordered_set<v3s16> m_inflight_blocks;
	u16 m_epoch = 0;
	std::mutex m_mutex;

	// TODO: Add callback to update these when g_settings changes, and update all meshes
	bool m_cache_smooth_lighting;
	bool m_cache_enable_water_reflections;
	bool m_cache_enable_waving_water;
	// Terraverse (sprint 85): where the camera is (nodes), for each mesh's
	// detail, and the rings it changes at (detail/sight.h's rule)
	std::atomic<s16> m_cam_x{ 0 }, m_cam_y{ 0 }, m_cam_z{ 0 };
	detail::Rings m_rings;
public:
	void setCamera(v3s16 node) { m_cam_x = node.X; m_cam_y = node.Y; m_cam_z = node.Z; }
	void see(detail::Sight sight) { m_rings.see(sight); }
	// The detail a mesh at block p would be made at now (MeshMakeData::m_detail)
	u8 detailAt(v3s16 p) const { return m_rings.wanted(p, distanceTo(p)); }
	// Mesh p is gone: the detail it was made at is let go of.
	void forgetDetail(v3s16 p) { m_rings.forget(p); }
private:
	// From the camera to the nearest of mesh p's area, nodes.
	float distanceTo(v3s16 p) const;

	void fillDataFromMapBlocks(QueuedMeshUpdate *q);
	void noteReads(const QueuedMeshUpdate &q);
	// Terraverse: what its crops are drawn by, now, and when it's to be drawn again (growth::Growth)
	void noteGrowth(QueuedMeshUpdate &q);
};

struct MeshUpdateResult
{
	v3s16 p = v3s16(-1338, -1338, -1338);
	std::unique_ptr<MapBlockMesh> mesh;
	u8 solid_sides;
	std::vector<v3s16> ack_list;
	std::vector<MapBlock*> map_blocks;
	u16 epoch = U16_MAX;
	bool urgent = false;
	u8 detail = 1; // Terraverse: the detail it was made at (MeshMakeData::m_detail)
	u64 queued = 0, asked = 0, popped = 0, made = 0; // Terraverse: as QueuedMeshUpdate's, and when it was made

	MeshUpdateResult() = default;

	/**
	 * Drop block references.
	 * @note not done by destructor, since this is only safe on main thread
	 */
	void dropBlocks();
};

class MeshUpdateManager;

class MeshUpdateWorkerThread : public UpdateThread
{
public:
	MeshUpdateWorkerThread(Client *client, MeshUpdateQueue *queue_in, MeshUpdateManager *manager);

protected:
	virtual void doUpdate();

private:
	Client *m_client;
	MeshUpdateQueue *m_queue_in;
	MeshUpdateManager *m_manager;

	// TODO: Add callback to update these when g_settings changes
	int m_generation_interval;
};

class MeshUpdateManager
{
public:
	MeshUpdateManager(Client *client);

	// Caches the block at p and its neighbors (if needed) and queues a mesh
	// update for the block at p
	void updateBlock(Map *map, v3s16 p, bool ack_block_to_server, bool urgent,
			bool update_neighbors = false);

	void putResult(MeshUpdateResult &&r);

	/// @note caller needs to refDrop() the affected map_blocks
	bool getNextResult(MeshUpdateResult &r);

	/**
	 * Forces all in-progress meshes to be re-generated and adds all passed
	 * positions to the queue.
	 * This is used after parameters the meshgen depends on have changed.
	 * @param pp block positions
	 */
	void forceRegenerate(Map *map, const std::vector<v3s16> &pp);

	/// @param finish if true, also clears updates that need to be acked to the server
	void clearAllQueues(bool finish);

	// Terraverse, an atlas: the meshes that read a block over a seam (made
	// again when it arrives)
	std::vector<v3s16> readersOf(v3s16 block) { return m_queue_in.readersOf(block); }
	// Terraverse, an atlas: queues the blocks whose geometry is found (each frame)
	void takePrepared(Map *map);
	// Terraverse: queues, a little a frame, what's asked that can wait (each frame)
	void takeAsked(Map *map);
	// Terraverse (sprint 85): where the camera is, and the detail a block's
	// mesh is made at from there
	void setCamera(v3s16 node) { m_camera = node; m_queue_in.setCamera(node); }
	v3s16 camera() const { return m_camera; } // (nodes)
	// How fine things are drawn from it (detail/sight.h)
	void see(detail::Sight sight) { m_queue_in.see(sight); }
	u8 detailAt(v3s16 p) const { return m_queue_in.detailAt(p); }
	void forgetDetail(v3s16 p) { m_queue_in.forgetDetail(p); }

	void start();
	void stop();
	void wait();

	bool isRunning();

private:
	typedef MutexedQueue<MeshUpdateResult> ResultQueue;

	void deferUpdate();

	// Epoch counter: used to identify outdated mesh results
	u16 m_epoch = 0;

	MeshUpdateQueue m_queue_in;
	v3s16 m_camera; // Terraverse: where the camera is (nodes), for what's asked to be queued nearest first
	MeshAsks m_asks{ { /*each_frame*/ std::chrono::microseconds(2000) } }; // Terraverse: what can wait for the frame's end
	ResultQueue m_queue_out;
	ResultQueue m_queue_out_urgent;

	std::vector<std::unique_ptr<MeshUpdateWorkerThread>> m_workers;
};
