// Terraverse: what a route costs. The numbers are for a person to read; what's checked is far looser, for a busy machine.
#include "library/universe/entities/navigate/tests/course.h"
#include <chrono>

using namespace course;

namespace {
template <class Work>
double ms(int times, Work work)
{
	const auto from = std::chrono::steady_clock::now();
	for (int i = 0; i < times; i++)
		work();
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count() / times;
}

// Hills 140 nodes a side, with pillars to go round.
Memory hills()
{
	Memory m;
	for (s16 x = -70; x <= 70; x++)
		for (s16 z = -70; z <= 70; z++) {
			const s16 top = (s16)std::lround(4 * std::sin(x * 0.11f) + 4 * std::cos(z * 0.09f));
			const bool pillar = (x * 7 + z * 13) % 23 == 0 && (x || z);
			for (s16 y = -14; y <= 20; y++)
				m.set({ x, y, z }, cell(y <= top || (pillar && y <= top + 4) ? '#' : '.'));
		}
	return m;
}
}

TEST_CASE("64 m over hills is planned in a few milliseconds")
{
	const Memory m = hills();
	const auto ground = [&](s16 x, s16 z) { s16 y = 20; while (m.at({ x, y, z }).top == 0) y--; return v3f(x, y + 0.5f, z); };
	const plan::Ask ask{ .from = ground(-32, -20), .goal = { .at = ground(32, 21), .within = 1.5f } };
	const Window w = m.window(v3s16(0, 0, 0));
	const plan::Route r = plan::route(w, ask);
	CHECK(r.end == plan::Route::End::Reaches);
	const double took = ms(20, [&] { plan::route(w, ask); });
	const double window = ms(200, [&] { m.window(v3s16(0, 0, 0)); });
	MESSAGE("64 m: ", took, " ms, ", r.looked, " places; a window: ", window, " ms");
	CHECK(took < 100);
}

TEST_CASE("the most a hopeless search costs")
{
	const Memory m = hills();
	const plan::Ask ask{ .from = v3f(1, 8.5f, 1), .goal = { .at = v3f(0, 60, 0), .within = 0.5f, .height = 1 } };
	const Window w = m.window(v3s16(0, 0, 0));
	plan::Route r;
	const double took = ms(1, [&] { r = plan::route(w, ask); });
	MESSAGE("hopeless: ", took, " ms, ", r.looked, " places");
	CHECK(r.end != plan::Route::End::Reaches);
	CHECK(took < 3000);
}
