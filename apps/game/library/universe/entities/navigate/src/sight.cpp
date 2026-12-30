#include "library/universe/entities/navigate/src/sight.h"

#include <cmath>
#include <limits>

namespace navigate {

namespace {

// Leaves, glass and water a ray goes through before it's lost.
constexpr int THROUGH = 6;

// Every node from `from` along `way` (a unit) for `far` nodes, in turn, till visit(p) says stop.
template <class Visit>
void walk(const v3f &from, const v3f &way, float far, Visit visit)
{
	v3s16 p = nodeOf(from);
	const auto setUp = [&](float at, float d, s16 node, float &next, float &each) {
		each = d == 0 ? std::numeric_limits<float>::infinity() : std::fabs(1 / d);
		next = d == 0 ? each : ((d > 0 ? node + 0.5f - at : at - node + 0.5f)) * each;
	};
	float nx, ny, nz, ex, ey, ez;
	setUp(from.X, way.X, p.X, nx, ex);
	setUp(from.Y, way.Y, p.Y, ny, ey);
	setUp(from.Z, way.Z, p.Z, nz, ez);
	for (float t = 0; t <= far;) {
		if (!visit(p))
			return;
		if (nx <= ny && nx <= nz) {
			t = nx, nx += ex, p.X += way.X > 0 ? 1 : -1;
		} else if (ny <= nz) {
			t = ny, ny += ey, p.Y += way.Y > 0 ? 1 : -1;
		} else {
			t = nz, nz += ez, p.Z += way.Z > 0 ? 1 : -1;
		}
	}
}

// The chunk a node's in, asked for once while a ray stays in it.
class Here
{
public:
	explicit Here(const Sight::There &there) : m_there(there) {}
	const Cell *at(v3s16 p)
	{
		const v3s16 c = chunkOf(p);
		if (!m_asked || c != m_at) {
			m_at = c;
			m_chunk = m_there(c);
			m_asked = true;
		}
		return m_chunk ? &m_chunk->cells[indexIn(p)] : nullptr;
	}

private:
	const Sight::There &m_there;
	v3s16 m_at;
	const Chunk *m_chunk = nullptr;
	bool m_asked = false;
};

} // namespace

void Sight::look(const Eye &eye, int rays, const There &there, Memory &memory)
{
	const v3f ahead(-std::sin(eye.yaw) * std::cos(eye.pitch), -std::sin(eye.pitch), std::cos(eye.yaw) * std::cos(eye.pitch));
	const v3f right(std::cos(eye.yaw), 0, std::sin(eye.yaw));
	const v3f up = ahead.crossProduct(right);
	const float wide = std::tan(eye.across / 2), high = std::tan(eye.tall / 2);
	Here here(there);
	for (int i = 0; i < rays; i++, m_ray++) {
		// the R2 sequence: each ray in the largest gap the ones before left
		const double u = std::fmod(0.5 + 0.7548776662466927 * m_ray, 1.0), v = std::fmod(0.5 + 0.5698402909980532 * m_ray, 1.0);
		v3f way = ahead + right * (float(u * 2 - 1) * wide) + up * (float(v * 2 - 1) * high);
		way.normalize();
		int through = 0;
		walk(eye.at, way, eye.far, [&](v3s16 p) {
			const Cell *c = here.at(p);
			if (!c || !c->known())
				return false;
			memory.set(p, *c);
			if (c->has(Cell::OPAQUE))
				return false;
			// (a run of the same thing that isn't open is one more to see through each node of it)
			if (c->top > 0 || c->has(Cell::WATER))
				through++;
			return through < THROUGH;
		});
	}
}

void Sight::feel(v3f foot, int reach, const There &there, Memory &memory)
{
	const v3s16 at = nodeOf(foot + v3f(0, 0.1f, 0));
	Here here(there);
	for (int y = -2; y <= 2; y++) // (from two under: a foot put over an edge finds the step down)
		for (int z = -reach; z <= reach; z++)
			for (int x = -reach; x <= reach; x++) {
				const v3s16 p = at + v3s16(x, y, z);
				if (const Cell *c = here.at(p); c && c->known())
					memory.set(p, *c);
			}
}

bool Sight::clear(v3f from, v3f to, const There &there)
{
	v3f way = to - from;
	const float far = way.getLength();
	if (far < 1e-3f)
		return true;
	way /= far;
	Here here(there);
	bool open = true;
	const v3s16 end = nodeOf(to);
	walk(from, way, far, [&](v3s16 p) {
		if (p == end)
			return false;
		const Cell *c = here.at(p);
		open = c && c->known() && !c->has(Cell::OPAQUE);
		return open;
	});
	return open;
}

} // namespace navigate
