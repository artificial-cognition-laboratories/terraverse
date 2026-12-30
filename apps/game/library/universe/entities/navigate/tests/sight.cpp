// Terraverse: what's seen is what the eye could see, and stays as it was seen.
#include "library/universe/entities/navigate/tests/course.h"

using namespace course;

namespace {

// Ground as it is, for an eye to look at: open over a floor at y = 0, and what a test puts there.
struct There
{
	std::unordered_map<v3s16, Chunk> chunks;
	There()
	{
		for (s16 x = -2; x <= 2; x++)
			for (s16 y = -1; y <= 1; y++)
				for (s16 z = -2; z <= 2; z++)
					chunks[{ x, y, z }].cells.fill(cell(y < 0 ? '#' : '.'));
	}
	void set(v3s16 p, char c) { chunks[chunkOf(p)].cells[indexIn(p)] = cell(c); }
	Sight::There asked()
	{
		return [this](v3s16 c) -> const Chunk * {
			const auto it = chunks.find(c);
			return it == chunks.end() ? nullptr : &it->second;
		};
	}
};

const Sight::Eye AHEAD{ .at = { 0, 1.6f, 0 } }; // looks +z

} // namespace

TEST_CASE("ore in the open's seen, behind rock it isn't, and behind the eye it isn't")
{
	There there;
	there.set({ 3, 1, 12 }, 'O');
	for (s16 x = -9; x <= -3; x++)
		for (s16 y = 0; y <= 6; y++)
			there.set({ x, y, 8 }, '#');
	there.set({ -5, 1, 12 }, 'O');
	there.set({ 0, 1, -8 }, 'O');
	Memory memory;
	Sight sight;
	sight.look(AHEAD, 20000, there.asked(), memory);
	// (a letter the course doesn't draw is open space of its own kind: seen through)
	CHECK(memory.at({ 3, 1, 12 }).known());
	CHECK_FALSE(memory.at({ -5, 1, 12 }).known());
	CHECK_FALSE(memory.at({ 0, 1, -8 }).known());
	CHECK(memory.at({ -5, 1, 8 }).known());
}

TEST_CASE("a second's rays fill in what's before it, near and middling")
{
	There there;
	Memory memory;
	Sight sight;
	for (int step = 0; step < 60; step++)
		sight.look(AHEAD, 400, there.asked(), memory);
	int seen = 0, all = 0;
	for (s16 z = 5; z <= 20; z++)
		for (s16 x = -4; x <= 4; x++) {
			all++;
			seen += memory.at({ x, -1, z }).known();
		}
	CHECK(seen >= all * 95 / 100);
}

TEST_CASE("what changes behind it is remembered as it was, till it's looked at again")
{
	There there;
	there.set({ 0, 0, 6 }, '#');
	Memory memory;
	Sight sight;
	sight.look(AHEAD, 8000, there.asked(), memory);
	REQUIRE(memory.at({ 0, 0, 6 }).top == 16);
	there.set({ 0, 0, 6 }, '.');
	Sight::Eye away = AHEAD;
	away.yaw = 3.1416f;
	sight.look(away, 8000, there.asked(), memory);
	CHECK(memory.at({ 0, 0, 6 }).top == 16);
	sight.look(AHEAD, 8000, there.asked(), memory);
	CHECK(memory.at({ 0, 0, 6 }).top == 0);
}

TEST_CASE("a window keeps what it held while the memory goes on")
{
	Memory memory;
	memory.set({ 1, 1, 1 }, cell('#'));
	const Window w = memory.window({ 0, 0, 0 });
	memory.set({ 1, 1, 1 }, cell('.'));
	CHECK(w.at({ 1, 1, 1 }).top == 16);
	CHECK(memory.at({ 1, 1, 1 }).top == 0);
	CHECK_FALSE(w.at({ 500, 0, 0 }).known());
}

TEST_CASE("the nearest are found, nearest first, and the furthest forgotten")
{
	Memory memory({ .chunks = 8 });
	for (s16 i = 1; i <= 40; i++)
		memory.set({ (s16)(i * 16), 0, 0 }, cell('#'));
	const auto found = memory.find({ 0, 0, 0 }, 200, 3, [](u16 what) { return what == '#'; });
	REQUIRE(found.size() == 3);
	CHECK(found[0].at == v3s16(16, 0, 0));
	CHECK(found[2].at == v3s16(48, 0, 0));
	memory.forget({ 0, 0, 0 });
	CHECK(memory.chunks() <= 8);
	CHECK(memory.at({ 16, 0, 0 }).known());
	CHECK_FALSE(memory.at({ 640, 0, 0 }).known());
}
