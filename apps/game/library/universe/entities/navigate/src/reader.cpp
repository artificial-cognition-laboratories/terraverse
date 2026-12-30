#include "library/universe/entities/navigate/src/reader.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace navigate {

namespace {

// How far in from a side a body's middle keeps, going through the middle of a node: its radius, less a little, so a
// door's leaf (three sixteenths) along the side isn't in its way.
constexpr float BODY = 0.2f;
// What feet go up without a jump, sixteenths: a node whose middle stands at two heights this near is a stair.
constexpr int STEP = 9;
// Where a side's height is read, in from it.
constexpr float INSET = 0.06f;

struct Point { float x, z; };
// The quarters of the middle, then the sides, in Cell's order.
constexpr Point QUARTERS[4] = { { 0.35f, 0.35f }, { 0.65f, 0.35f }, { 0.35f, 0.65f }, { 0.65f, 0.65f } };
constexpr Point SIDES[4] = { { INSET, 0.5f }, { 1 - INSET, 0.5f }, { 0.5f, INSET }, { 0.5f, 1 - INSET } };

// A slope steeper than this isn't stood on (movement's SLOPE, 50°): its normal's height, at the least.
constexpr float STANDS = 0.6428f;

u8 sixteenths(float h) { return (u8)std::clamp((int)std::lround(h * STEPS), 0, 2 * STEPS); }
// The top of the hull of `points` over a place: how high, and how level (its normal's height, 1 flat). None: it isn't there.
struct Top { float height, level; };
std::optional<Top> topAt(const std::vector<v3f> &points, Point at);

} // namespace

Reader::Reader() : m_nodes(SPAN * SPAN * SPAN) {}

void Reader::node(int x, int y, int z, u16 what, u16 is, bool stops)
{
	Node &n = m_nodes[Chunk::index(x, y, z)];
	n.what = what;
	n.is = is;
	n.stops = stops;
}

void Reader::box(const aabb3f &b)
{
	// (a box is its node's, though it may stand over it: a fence's)
	const v3s16 p = nodeOf(v3f((b.MinEdge.X + b.MaxEdge.X) / 2, std::min(b.MinEdge.Y + 0.01f, b.MaxEdge.Y), (b.MinEdge.Z + b.MaxEdge.Z) / 2));
	if (p.X < 0 || p.Y < 0 || p.Z < 0 || p.X >= SPAN || p.Y >= SPAN || p.Z >= SPAN)
		return;
	Stands &s = m_nodes[Chunk::index(p.X, p.Y, p.Z)].stands;
	const float x0 = b.MinEdge.X - p.X + 0.5f, x1 = b.MaxEdge.X - p.X + 0.5f;
	const float z0 = b.MinEdge.Z - p.Z + 0.5f, z1 = b.MaxEdge.Z - p.Z + 0.5f;
	const u8 low = sixteenths(b.MinEdge.Y - p.Y + 0.5f), high = sixteenths(b.MaxEdge.Y - p.Y + 0.5f);
	const auto over = [&](float ax, float bx, float az, float bz) { return x0 < bx && x1 > ax && z0 < bz && z1 > az; };
	const float mid = 0.5f, far = 1 - BODY;
	const bool quarters[4] = { over(BODY, mid, BODY, mid), over(mid, far, BODY, mid), over(BODY, mid, mid, far), over(mid, far, mid, far) };
	const bool sides[4] = { over(0, BODY, BODY, far), over(far, 1, BODY, far), over(BODY, far, 0, BODY), over(BODY, far, far, 1) };
	s.any = true;
	for (int i = 0; i < 4; i++) {
		if (quarters[i])
			s.middle[i] = std::max(s.middle[i], high);
		if (sides[i])
			s.sides[i] = std::max(s.sides[i], high);
	}
	if (quarters[0] || quarters[1] || quarters[2] || quarters[3] || sides[0] || sides[1] || sides[2] || sides[3])
		s.from = std::min(s.from, low);
}

void Reader::hull(const v3f &at, const std::vector<v3f> &points)
{
	const v3s16 p = nodeOf(at);
	if (p.X < 0 || p.Y < 0 || p.Z < 0 || p.X >= SPAN || p.Y >= SPAN || p.Z >= SPAN)
		return;
	Stands &s = m_nodes[Chunk::index(p.X, p.Y, p.Z)].stands;
	s.any = true;
	s.from = 0;
	s.sloped = true;
	if (const std::optional<Top> t = topAt(points, { 0.5f, 0.5f }))
		s.centre = std::max(s.centre, sixteenths(t->height));
	for (int i = 0; i < 4; i++) {
		if (const std::optional<Top> t = topAt(points, QUARTERS[i]))
			s.middle[i] = std::max(s.middle[i], sixteenths(t->height));
		const std::optional<Top> t = topAt(points, SIDES[i]);
		if (!t)
			continue;
		const u8 high = sixteenths(t->height);
		if (high >= s.sides[i])
			s.steep = (s.steep & ~(1 << i)) | (t->level < STANDS ? 1 << i : 0);
		s.sides[i] = std::max(s.sides[i], high);
	}
}

Chunk Reader::done() const
{
	Chunk out;
	for (size_t i = 0; i < m_nodes.size(); i++) {
		const Node &n = m_nodes[i];
		Cell &c = out.cells[i];
		c.what = n.what;
		c.is = n.is | Cell::KNOWN;
		if (!n.stops)
			continue;
		if (!n.stands.any) {
			c.top = STEPS;
			c.sides.fill(STEPS);
			continue;
		}
		const auto [least, most] = std::minmax_element(n.stands.middle.begin(), n.stands.middle.end());
		// a stair stands at its lower half, which feet go up from; anything else, at its highest
		c.top = *least > 0 && *most - *least <= STEP ? *least : *most;
		c.sides = n.stands.sides;
		if (n.stands.sloped) {
			c.top = n.stands.centre;
			c.steep = n.stands.steep;
			c.is |= Cell::SLOPE | (c.steep == 0xf ? Cell::STEEP : 0);
		}
		c.from = n.stands.from == 255 ? 0 : std::min<u8>(n.stands.from, STEPS);
		// a trapdoor lying flat is a floor or a ceiling, not a way that's shut
		if (*std::max_element(c.sides.begin(), c.sides.end()) <= STEP || c.from > STEP)
			c.is &= ~Cell::DOOR;
	}
	return out;
}

namespace {

std::optional<Top> topAt(const std::vector<v3f> &points, Point at)
{
	std::optional<Top> best;
	const float x = at.x - 0.5f, z = at.z - 0.5f;
	for (size_t a = 0; a < points.size(); a++)
		for (size_t b = a + 1; b < points.size(); b++)
			for (size_t c = b + 1; c < points.size(); c++) {
				const v3f &p = points[a], &q = points[b], &r = points[c];
				const float area = (q.X - p.X) * (r.Z - p.Z) - (r.X - p.X) * (q.Z - p.Z);
				if (std::fabs(area) < 1e-5f)
					continue;
				const float u = ((x - p.X) * (r.Z - p.Z) - (r.X - p.X) * (z - p.Z)) / area;
				const float v = ((q.X - p.X) * (z - p.Z) - (x - p.X) * (q.Z - p.Z)) / area;
				if (u < -1e-4f || v < -1e-4f || u + v > 1 + 1e-4f)
					continue;
				const float h = p.Y + u * (q.Y - p.Y) + v * (r.Y - p.Y) + 0.5f;
				if (best && h <= best->height)
					continue;
				const v3f across = (q - p).crossProduct(r - p);
				best = Top{ h, std::fabs(across.Y) / across.getLength() };
			}
	return best;
}

} // namespace

} // namespace navigate
