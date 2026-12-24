// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/render/gputime/gputime.h"
#include "library/platform/trace/trace.h"
#include <IVideoDriver.h>
#include <mt_opengl.h>
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace gpu {

using GLuint = unsigned int; // as mt_opengl.h types them (privately)
using GLuint64 = std::uint64_t;

namespace {
// frames in flight: a frame's queries are read this many frames on
constexpr size_t RING = 4;
Clock::Impl *g_clock = nullptr; // the installed clock (install)
} // namespace

// What a counted part's pipeline reports, each a query of its own (Count::Pipeline)
struct Stat
{
	unsigned target;
	const char *name;
};
constexpr std::array<Stat, 7> STATS{ {
	{ OpenGLProcedures::VERTICES_SUBMITTED, "Vertices" },
	{ OpenGLProcedures::VERTEX_SHADER_INVOCATIONS, "Vertices shaded" },
	{ OpenGLProcedures::PRIMITIVES_SUBMITTED, "Triangles submitted" },
	{ OpenGLProcedures::CLIPPING_INPUT_PRIMITIVES, "Triangles to the clipper" },
	{ OpenGLProcedures::CLIPPING_OUTPUT_PRIMITIVES, "Triangles in view" },
	{ OpenGLProcedures::FRAGMENT_SHADER_INVOCATIONS, "Fragments shaded" },
	{ OpenGLProcedures::SAMPLES_PASSED, "Samples passed depth" },
} };

// A part's names as counters, interned once
struct Names
{
	std::string gpu, draws, triangles;
	std::array<std::string, STATS.size()> stats;
};

struct Clock::Impl
{
	video::IVideoDriver &driver;
	const bool timed; // timestamp queries there
	const bool counted; // pipeline statistics there (Count::Pipeline)
	bool counting = false; // a counted part's queries running now

	// A part as timed in one frame: its two timestamps' queries
	struct Part
	{
		const Names *names;
		GLuint begin, end;
		u32 draws0, triangles0;
		std::array<GLuint, STATS.size()> stats{}; // a counted part's, else none
	};
	struct Frame
	{
		std::vector<Part> parts;
		std::vector<GLuint> spare;  // timestamp queries made, free for reuse
		std::array<std::vector<GLuint>, STATS.size()> spare_stats; // each statistic's (a query keeps the kind it's first used as)
		GLuint start = 0, edge = 0; // the frame's begin() and end
		bool issued = false;
		bool started = false; // begin() this frame
	};
	std::array<Frame, RING> ring;
	size_t now = 0;
	std::unordered_map<std::string, Names> names;

	// a query from `spare`, or a new one
	static GLuint query(std::vector<GLuint> &spare)
	{
		if (!spare.empty()) {
			GLuint q = spare.back();
			spare.pop_back();
			return q;
		}
		GLuint q = 0;
		GL.GenQueries(1, &q);
		return q;
	}

	GLuint stamp(Frame &f)
	{
		GLuint q = query(f.spare);
		GL.QueryCounter(q, GL.TIMESTAMP);
		return q;
	}

	const Names &named(std::string_view name)
	{
		auto it = names.find(std::string(name));
		if (it == names.end()) {
			const std::string n(name);
			Names named{ "GPU: " + n + " [us]", "Draws: " + n + " [#]", "Triangles: " + n + " [#]", {} };
			for (size_t i = 0; i < STATS.size(); i++)
				named.stats[i] = std::string(STATS[i].name) + ": " + n + " [#]";
			it = names.emplace(n, std::move(named)).first;
		}
		return it->second;
	}

	// a frame issued RING frames ago, its queries long done: reported, and freed
	void read(Frame &f)
	{
		if (!f.issued)
			return;
		const auto at = [](GLuint q) {
			GLuint64 t = 0;
			GL.GetQueryObjectui64v(q, GL.QUERY_RESULT, &t);
			return t;
		};
		for (const Part &p : f.parts) {
			if (p.begin && p.end) {
				trace::count(p.names->gpu, (double)(at(p.end) - at(p.begin)) / 1000.0, trace::Fold::Sum);
				f.spare.push_back(p.begin);
				f.spare.push_back(p.end);
			}
			if (p.stats[0]) {
				for (size_t i = 0; i < STATS.size(); i++)
					trace::count(p.names->stats[i], (double)at(p.stats[i]), trace::Fold::Sum);
				for (size_t i = 0; i < STATS.size(); i++)
					f.spare_stats[i].push_back(p.stats[i]);
			}
		}
		if (f.started)
			trace::count("GPU: frame [us]", (double)(at(f.edge) - at(f.start)) / 1000.0, trace::Fold::Last);
		f.started = false;
		f.parts.clear();
		f.issued = false;
	}
};

Clock::Clock(Opts o) :
	m(std::make_unique<Impl>(Impl{ o.driver, GL.QueryCounter != nullptr && GL.GetQueryObjectui64v != nullptr,
		GL.BeginQuery != nullptr && GL.GetQueryObjectui64v != nullptr && GL.IsExtensionPresent("GL_ARB_pipeline_statistics_query") }))
{}

Clock::~Clock()
{
	if (g_clock == m.get())
		g_clock = nullptr;
	if (!m->timed)
		return;
	for (Impl::Frame &f : m->ring) {
		for (const Impl::Part &p : f.parts) {
			for (GLuint q : { p.begin, p.end })
				if (q)
					GL.DeleteQueries(1, &q);
			for (GLuint q : p.stats)
				if (q)
					GL.DeleteQueries(1, &q);
		}
		for (GLuint q : f.spare)
			GL.DeleteQueries(1, &q);
		for (const std::vector<GLuint> &spare : f.spare_stats)
			for (GLuint q : spare)
				GL.DeleteQueries(1, &q);
		for (GLuint q : { f.start, f.edge })
			if (q)
				GL.DeleteQueries(1, &q);
	}
}

void Clock::begin()
{
	if (!m->timed)
		return;
	Impl::Frame &f = m->ring[m->now];
	if (!f.start)
		GL.GenQueries(1, &f.start);
	GL.QueryCounter(f.start, GL.TIMESTAMP);
	f.started = true;
}

void Clock::frame()
{
	const video::SFrameStats &stats = m->driver.getFrameStats();
	trace::count("Draws: frame [#]", stats.Drawcalls, trace::Fold::Last);
	trace::count("Triangles: frame [#]", stats.PrimitivesDrawn, trace::Fold::Last);
	// what the counted parts' fragments and samples are set against (each sample of a multisampled target counted)
	const core::dimension2du screen = m->driver.getScreenSize();
	trace::count("Screen: pixels [#]", (double)screen.Width * screen.Height, trace::Fold::Last);
	if (!m->timed)
		return;
	Impl::Frame &f = m->ring[m->now];
	// the frame's end (the next one's start)
	if (!f.edge)
		GL.GenQueries(1, &f.edge);
	GL.QueryCounter(f.edge, GL.TIMESTAMP);
	f.issued = true;
	// the oldest frame, about to be reused: its queries are done by now
	m->now = (m->now + 1) % RING;
	m->read(m->ring[m->now]);
}

void install(Clock *clock)
{
	g_clock = clock ? clock->m.get() : nullptr;
}

Zone::Zone(std::string_view name, Count count) noexcept :
	m_clock(g_clock), m_slot(-1)
{
	if (!m_clock)
		return;
	Clock::Impl &c = *m_clock;
	Clock::Impl::Frame &f = c.ring[c.now];
	const video::SFrameStats &stats = c.driver.getFrameStats();
	Clock::Impl::Part part{ &c.named(name), c.timed ? c.stamp(f) : 0, 0, stats.Drawcalls, stats.PrimitivesDrawn };
	if (count == Count::Pipeline && c.counted) {
		if (c.counting) {
			trace::count("GPU: counted parts nested [#]", 1, trace::Fold::Sum);
		} else {
			for (size_t i = 0; i < STATS.size(); i++) {
				part.stats[i] = Clock::Impl::query(f.spare_stats[i]);
				GL.BeginQuery(STATS[i].target, part.stats[i]);
			}
			c.counting = true;
		}
	}
	f.parts.push_back(part);
	m_slot = (int)f.parts.size() - 1;
}

Zone::~Zone() noexcept
{
	if (!m_clock || m_slot < 0)
		return;
	Clock::Impl &c = *m_clock;
	Clock::Impl::Frame &f = c.ring[c.now];
	Clock::Impl::Part &p = f.parts[m_slot];
	if (p.stats[0]) {
		for (const Stat &s : STATS)
			GL.EndQuery(s.target);
		c.counting = false;
	}
	if (c.timed)
		p.end = c.stamp(f);
	const video::SFrameStats &stats = c.driver.getFrameStats();
	trace::count(p.names->draws, stats.Drawcalls - p.draws0, trace::Fold::Sum);
	trace::count(p.names->triangles, stats.PrimitivesDrawn - p.triangles0, trace::Fold::Sum);
}

} // namespace gpu
