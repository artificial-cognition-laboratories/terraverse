// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/universe/entities/figure/src/baked.h"
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

namespace figure::baked {

namespace {

// Changed whenever what's written changes: Cycle's or Clip's fields, or their order here.
constexpr uint32_t VERSION = 1;
constexpr char MAGIC[8] = { 'T', 'V', 'M', 'O', 'T', 'I', 'O', 'N' };

// Values in, bytes out, in the order read takes them back
class Writer
{
public:
	template <typename T> void value(const T &v)
	{
		static_assert(std::is_trivially_copyable_v<T>);
		const size_t at = m_out.size();
		m_out.resize(at + sizeof v);
		std::memcpy(&m_out[at], &v, sizeof v); // (the value's own bytes: what Reader copies back)
	}
	void text(const std::string &s)
	{
		value((uint32_t)s.size());
		m_out += s;
	}
	std::string take() { return std::move(m_out); }

private:
	std::string m_out;
};

// A bake's bytes, taken in order; one past its end is a bake cut short
class Reader
{
public:
	Reader(const std::string &bytes, const std::string &where) : m_bytes(bytes), m_where(where) {}
	template <typename T> T value()
	{
		static_assert(std::is_trivially_copyable_v<T>);
		T v;
		std::memcpy(&v, take(sizeof v), sizeof v);
		return v;
	}
	std::string text()
	{
		const uint32_t n = value<uint32_t>();
		return std::string(take(n), n);
	}
	void end() const
	{
		if (m_at != m_bytes.size())
			throw CatalogueError(m_where + ": more than a catalogue in it");
	}

private:
	const char *take(size_t n)
	{
		if (m_bytes.size() - m_at < n)
			throw CatalogueError(m_where + ": cut short (stage again: bun run stage)");
		const char *at = m_bytes.data() + m_at;
		m_at += n;
		return at;
	}
	const std::string &m_bytes;
	const std::string &m_where;
	size_t m_at = 0;
};

void put(Writer &w, const Cycle &c);
void put(Writer &w, const Clip &c);
template <typename T> void put(Writer &w, const std::map<std::string, Catalogue::Role<T>> &roles);
Cycle cycle(Reader &r);
Clip clip(Reader &r);
template <typename T, typename F> std::map<std::string, Catalogue::Role<T>> roles(Reader &r, F one);
std::string slurp(const std::filesystem::path &path);

} // namespace

std::string bytes(const Catalogue &c)
{
	Writer w;
	for (char m : MAGIC)
		w.value(m);
	w.value(VERSION);
	w.value((uint32_t)JOINTS);
	w.value((uint32_t)PHASES);
	put(w, c.cycles());
	put(w, c.clips());
	return w.take();
}

Catalogue read(const std::string &bytes, const std::string &where)
{
	Reader r(bytes, where);
	for (char m : MAGIC)
		if (r.value<char>() != m)
			throw CatalogueError(where + ": not a baked motion store");
	const uint32_t version = r.value<uint32_t>(), joints = r.value<uint32_t>(), phases = r.value<uint32_t>();
	if (version != VERSION || joints != JOINTS || phases != PHASES)
		throw CatalogueError(where + ": baked by another build (version " + std::to_string(version) + ", this one reads " +
				std::to_string(VERSION) + "): stage again (bun run stage)");
	auto cycles = roles<Cycle>(r, cycle);
	auto clips = roles<Clip>(r, clip);
	r.end();
	return Catalogue::made(std::move(cycles), std::move(clips), where);
}

void bake(const std::string &dir)
{
	write(Catalogue::open(dir), dir);
}

void write(const Catalogue &c, const std::string &dir)
{
	const std::filesystem::path path = std::filesystem::path(dir) / FILE, part = path.string() + ".part";
	{
		std::ofstream out(part, std::ios::binary | std::ios::trunc);
		const std::string b = bytes(c);
		if (!out.write(b.data(), (std::streamsize)b.size()))
			throw CatalogueError(part.string() + ": can't be written");
	}
	std::error_code e;
	std::filesystem::rename(part, path, e); // (whole or not at all: a game starting meanwhile reads the last)
	if (e)
		throw CatalogueError(path.string() + ": can't be written: " + e.message());
}

Catalogue open(const std::string &dir)
{
	const std::filesystem::path path = std::filesystem::path(dir) / FILE;
	return read(slurp(path), path.string());
}

namespace {

void put(Writer &w, const Cycle &c)
{
	w.value(c.pace);
	w.value(c.period);
	w.value(c.strides);
	w.value(c.way);
	w.value(c.at);
	w.value(c.down);
	w.text(c.about);
	w.value(c.score);
	w.text(c.notes);
}

void put(Writer &w, const Clip &c)
{
	w.value(c.fps);
	w.value(c.frames);
	w.value(c.off);
	w.value(c.back);
	w.value(c.hit);
	w.value(c.pace);
	for (const Frame &f : c.at)
		w.value(f);
	for (const Down &d : c.down)
		w.value(d);
	w.text(c.about);
	w.value(c.score);
	w.text(c.notes);
}

template <typename T> void put(Writer &w, const std::map<std::string, Catalogue::Role<T>> &roles)
{
	w.value((uint32_t)roles.size());
	for (const auto &[name, role] : roles) {
		w.text(name);
		w.text(role.chosen);
		w.value((uint32_t)role.variants.size());
		for (const auto &[variant, v] : role.variants) {
			w.text(variant);
			put(w, v);
		}
	}
}

Cycle cycle(Reader &r)
{
	Cycle c;
	c.pace = r.value<float>();
	c.period = r.value<float>();
	c.strides = r.value<int>();
	c.way = r.value<float>();
	c.at = r.value<std::array<Frame, PHASES>>();
	c.down = r.value<std::array<Down, PHASES>>();
	c.about = r.text();
	c.score = r.value<float>();
	c.notes = r.text();
	return c;
}

Clip clip(Reader &r)
{
	Clip c;
	c.fps = r.value<float>();
	c.frames = r.value<int>();
	c.off = r.value<int>();
	c.back = r.value<int>();
	c.hit = r.value<int>();
	c.pace = r.value<float>();
	if (c.frames < 2)
		throw CatalogueError("a baked clip with " + std::to_string(c.frames) + " frames");
	c.at.reserve(c.frames);
	c.down.reserve(c.frames);
	for (int f = 0; f < c.frames; f++)
		c.at.push_back(r.value<Frame>());
	for (int f = 0; f < c.frames; f++)
		c.down.push_back(r.value<Down>());
	c.about = r.text();
	c.score = r.value<float>();
	c.notes = r.text();
	return c;
}

template <typename T, typename F> std::map<std::string, Catalogue::Role<T>> roles(Reader &r, F one)
{
	std::map<std::string, Catalogue::Role<T>> out;
	const uint32_t n = r.value<uint32_t>();
	for (uint32_t i = 0; i < n; i++) {
		std::string name = r.text();
		Catalogue::Role<T> role{ r.text(), {} };
		const uint32_t variants = r.value<uint32_t>();
		for (uint32_t v = 0; v < variants; v++) {
			std::string variant = r.text();
			role.variants.emplace(std::move(variant), one(r));
		}
		out.emplace(std::move(name), std::move(role));
	}
	return out;
}

std::string slurp(const std::filesystem::path &path)
{
	std::ifstream in(path, std::ios::binary);
	if (!in)
		throw CatalogueError(path.string() + ": not there: the motion store isn't baked (stage again: bun run stage)");
	std::ostringstream all;
	all << in.rdbuf();
	return all.str();
}

} // namespace

} // namespace figure::baked
