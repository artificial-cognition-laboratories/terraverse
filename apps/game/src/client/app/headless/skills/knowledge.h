// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/universe/entities/navigate/navigate.h"
#include "src/client/app/headless/fit.h"
#include "src/engine/runtime/sim/machines/workshop/footing.h"
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

class Client;

namespace headless {

/*
	What a body knows of the ground (sprint 209): the map's blocks round it as its feet would meet them, and of those,
	what its eyes have met. A skill asks of it, and is answered when it's been worked out.

	Threads: one of its own, which has the memory, looks, finds and plans. The body's thread only copies a few blocks a
	step (Footing::take) and hands them over; everything else crosses as a job in and a future out. The node definitions
	and the atlas are read by both, and written by neither once the content's been received.
*/
class Knowledge
{
public:
	struct Opts
	{
		Client &client;
		Fit::Knows knows;
	};
	explicit Knowledge(Opts o);
	~Knowledge();

	// What a job has to work from, on the knowledge's own thread.
	struct Ground
	{
		navigate::Memory &memory;
		const navigate::Sight::There &there; // as it is now, as far as the client's been sent it
	};

	// A step of the body's: the eye looks from here, and what's changed or come into reach is copied over.
	void step(const navigate::Sight::Eye &eye, const v3f &foot);
	// It's somewhere its memory's places mean nothing (another grid of the planet): forgotten.
	void moved();
	// Worked out on the thread, in turn. What it throws, the future's get() does.
	template <class F> auto ask(F work) -> std::future<std::invoke_result_t<F, const Ground &>>
	{
		auto task = std::make_shared<std::packaged_task<std::invoke_result_t<F, const Ground &>(const Ground &)>>(std::move(work));
		auto answer = task->get_future();
		post([task](const Ground &g) { (*task)(g); });
		return answer;
	}
	Fit::Knows knows() const { return m_knows; }

private:
	using Job = std::function<void(const Ground &)>;
	using Block = std::pair<v3s16, std::shared_ptr<const workshop::Footing>>;
	struct Look
	{
		navigate::Sight::Eye eye;
		v3f foot;
	};
	void post(Job job);
	void work(); // the thread
	// Copied and handed over, if it's there; whether it was.
	bool read(v3s16 block);

	Client &m_client;
	Fit::Knows m_knows;

	// the body's thread's
	std::vector<v3s16> m_round;             // every block in reach, from the nearest out, from the one it's in
	size_t m_next = 0;                      // which of them is looked at next
	v3s16 m_middle{ 32767, 32767, 32767 };
	std::unordered_set<v3s16> m_read;       // handed over, and not changed since
	std::shared_ptr<std::unordered_set<v3s16>> m_changed = std::make_shared<std::unordered_set<v3s16>>(); // the client's to add to
	int m_wait = 0;                         // steps till it looks again

	// both threads', under the mutex
	std::mutex m_mutex;
	std::condition_variable m_wake;
	std::deque<Job> m_jobs;
	std::deque<Block> m_blocks;
	std::optional<Look> m_look; // where from, when it's to look; only the newest matters
	bool m_stop = false;

	std::thread m_thread; // last: it runs over everything above
};

// Whether what was asked of it has been answered.
template <class T> bool ready(const std::future<T> &f) { return f.valid() && f.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }

} // namespace headless
