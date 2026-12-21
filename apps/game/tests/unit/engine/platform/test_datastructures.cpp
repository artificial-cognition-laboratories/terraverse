// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 sfan5

#include "tests/unit/unit.h"

#include "src/engine/platform/util/data/container.h"
#include "src/engine/platform/util/math/bitmap.h"

namespace {

struct TrackerState {
	bool copied = false;
	bool deleted = false;
};

class Tracker {
	TrackerState *res = nullptr;

	inline void trackDeletion() { res && (res->deleted = true); }

public:
	Tracker() {}
	Tracker(TrackerState &res) : res(&res) {}

	operator bool() const { return !!res; }

	Tracker(const Tracker &other) { *this = other; }
	Tracker &operator=(const Tracker &other) {
		trackDeletion();
		res = other.res;
		res && (res->copied = true);
		return *this;
	}
	Tracker(Tracker &&other) { *this = std::move(other); }
	Tracker &operator=(Tracker &&other) {
		trackDeletion();
		res = other.res;
		other.res = nullptr;
		return *this;
	}

	~Tracker() { trackDeletion(); }
};


void checkBitmap(u32 w, u32 h);

} // namespace

TEST_CASE("ModifySafeMap: overwriting during iteration deletes the old value without copying")
{
	ModifySafeMap<int, Tracker> map;
	TrackerState t0, t1;

	// no-copy put
	map.put(1, Tracker(t0));
	CHECK(!t0.copied);
	CHECK(!t0.deleted);

	// overwrite during iter
	bool once = false;
	for (auto &it : map.iter()) {
		(void)it;
		map.put(1, Tracker(t1));
		CHECK(t0.deleted);
		CHECK(!t1.copied);
		CHECK(!t1.deleted);
		if ((once |= 1))
			break;
	}
	CHECK(once);

	map.clear(); // ASan complains about stack-use-after-scope otherwise
}

TEST_CASE("ModifySafeMap: overwriting a key deletes the old value")
{
	ModifySafeMap<int, Tracker> map;
	TrackerState t0, t1;

	// overwrite
	map.put(1, Tracker(t0));
	map.put(1, Tracker(t1));
	CHECK(t0.deleted);
	CHECK(!t1.copied);
	CHECK(!t1.deleted);

	map.clear();
}

TEST_CASE("ModifySafeMap: take keeps the value, remove during iteration deletes it")
{
	ModifySafeMap<int, Tracker> map;
	TrackerState t0, t1;

	// take
	map.put(1, Tracker(t0));
	{
		auto v = map.take(1);
		CHECK(!t0.copied);
		CHECK(!t0.deleted);
	}
	CHECK(t0.deleted);

	// remove during iter
	map.put(1, Tracker(t1));
	for (auto &it : map.iter()) {
		(void)it;
		map.remove(1);
		CHECK(t1.deleted);
		break;
	}
}

TEST_CASE("ModifySafeMap: overwrite and take during iteration")
{
	ModifySafeMap<int, u32> map;

	// overwrite + take during iter
	map.put(1, 100);
	for (auto &it : map.iter()) {
		(void)it;
		map.put(1, 200);
		u32 taken = map.take(1);
		CHECK(taken == 200);
		break;
	}

	CHECK(map.get(1) == u32());
	CHECK(map.size() == 0);
}

TEST_CASE("ModifySafeMap: overwriting twice during iteration")
{
	ModifySafeMap<int, u32> map;

	// overwrite 2x during iter
	map.put(9001, 9001);
	for (auto &it : map.iter()) {
		(void)it;
		map.put(1, 100);
		map.put(1, 200);
		CHECK(map.get(1) == 200);
		break;
	}
}

TEST_CASE("Bitmap: set, unset and toggle, with and without bits of padding")
{
	checkBitmap(1, 7); // 1 bit of padding
	checkBitmap(7, 1); // ^
	checkBitmap(3, 3); // 7
	checkBitmap(4, 4); // 0
}

namespace {

void checkBitmap(u32 w, u32 h)
{
	Bitmap b(w, h);

	CHECK(b.none());
	b.reset(true);
	CHECK(b.all());
	// touch the last value specifically because it may be next to padding (special handling)
	CHECK(b.get(w-1, h-1));
	b.toggle(w-1, h-1);
	CHECK(!b.all());
	CHECK(!b.none());
	b.reset(false);
	CHECK(b.none());

	for (u32 x = 0; x < w; x++)
	for (u32 y = 0; y < h; y++)
		b.set(x, y);
	CHECK(b.all());
	for (u32 x = 0; x < w; x++)
	for (u32 y = 0; y < h; y++)
		b.unset(x, y);
	CHECK(b.none());
}

} // namespace
