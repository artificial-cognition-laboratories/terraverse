// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/world/blocks/edit_latency.h"
#include "library/platform/trace/trace.h"
#include "src/engine/runtime/state/map/block/mapblock.h"
#include <algorithm>

namespace {

constexpr u64 KEPT = 3'000'000'000;  // ns an edit's watched for
constexpr u64 PRESSED = 1'000'000'000; // ns a press stays an edit's start (a dig's time, at most)

void report(const char *name, u64 from, u64 to);
bool inCell(v3s16 node, v3s16 corner, u16 cell);

} // namespace

void EditLatency::pressed()
{
	m_press = trace::now();
}

void EditLatency::predicted(v3s16 node)
{
	const u64 now = trace::now();
	std::erase_if(m_edits, [&](const Edit &e) { return now - e.predicted > KEPT; });
	// held, the next block's dug with no press of its own: timed from its prediction
	const bool press = m_press && now - m_press < PRESSED;
	m_edits.push_back({ .node = node, .press = press ? m_press : now, .predicted = now });
	if (press)
		report("Build: press → predicted [ms]", m_press, now);
	m_press = 0;
}

void EditLatency::answered(v3s16 node)
{
	const u64 now = trace::now();
	for (Edit &e : m_edits)
		if (e.node == node && !e.answered) {
			e.answered = now;
			report("Build: press → server [ms]", e.press, now);
			return;
		}
}

void EditLatency::adopted(const Mesh &m)
{
	const u64 now = trace::now();
	if (m.urgent && m.queued && m.made) {
		report("Mesh urgent: queued → taken [ms]", m.queued, m.popped);
		report("Mesh urgent: making [ms]", m.popped, m.made);
		report("Mesh urgent: made → in [ms]", m.made, now);
	}
	for (Edit &e : m_edits) {
		if (!inCell(e.node, m.corner, m.cell))
			continue;
		if (!e.seen && m.asked >= e.predicted) {
			e.seen = true;
			report("Build: predicted → seen [ms]", e.predicted, now);
			report("Build: press → seen [ms]", e.press, now);
		}
		if (e.answered && !e.confirmed && m.asked >= e.answered) {
			e.confirmed = true;
			report("Build: server → seen [ms]", e.answered, now);
		}
	}
}

namespace {

void report(const char *name, u64 from, u64 to)
{
	trace::count(name, (to - from) / 1e6, trace::Fold::Max);
}

bool inCell(v3s16 node, v3s16 corner, u16 cell)
{
	const v3s16 block = getNodeBlockPos(node) - corner;
	return block.X >= 0 && block.Y >= 0 && block.Z >= 0 && block.X < cell && block.Y < cell && block.Z < cell;
}

} // namespace
