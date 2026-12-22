// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "library/render/sound/src/bed.h"
#include "library/render/sound/src/catalogue.h"
#include "library/render/sound/src/fields.h"
#include <json/json.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace sound::bed {

namespace {

constexpr int CHUNK = 64;          // frames rendered with one setting of everything that changes slowly
constexpr float EASE = 0.4f;       // s for a scene's change to come most of the way in
constexpr std::size_t MOST = 96;   // rustles sounding at once
constexpr float PI = 3.14159265f;
constexpr float EARTH = 1.225f;    // kg/m³: the air the levels are written for
const char *NOTE = "The bed (sprint 189): what wind and leaves sound like, synthesized as they play, shaped by the "
		"weather and what's around the listener (library/render/sound/src/bed.h says each field). Tuned by ear in "
		"the sound lab (bun dev:sound).";

float decibels(float db) { return std::pow(10.0f, db / 20.0f); }
float loudness(double sumSquares, std::size_t n);
// 0 below `from`, 1 above twice it, smooth between
float fade(float v, float from);
// A state-variable filter's coefficient for a corner at `hz`, kept where it's stable
float coefficient(float hz, int rate);

namespace read {
Wind wind(const Json::Value &v, const std::string &at);
Leaves leaves(const Json::Value &v, const std::string &at);
} // namespace read

} // namespace

Bed::Bed(Opts o) :
	m_def(o.def),
	m_rate(o.rate),
	m_random(o.seed ? o.seed : 1)
{
	m_rustles.reserve(MOST);
}

void Bed::scene(const Scene &s)
{
	m_scene = s;
	if (m_placed)
		return;
	m_placed = true;
	m_speed = std::max(0.0f, s.wind);
	m_from = s.from;
	m_leaves = std::clamp(s.leaves, 0.0f, 1.0f);
	m_open = std::clamp(s.open, 0.0f, 1.0f);
	m_density = std::max(0.0f, s.density);
}

void Bed::render(std::span<float> out)
{
	const std::size_t frames = out.size() / 2;
	const float dt = float(CHUNK) / float(m_rate);
	const float ease = 1.0f - std::exp(-dt / EASE);
	double windSq = 0, leavesSq = 0, totalSq = 0;
	for (std::size_t start = 0; start < frames; start += CHUNK) {
		m_speed += (std::max(0.0f, m_scene.wind) - m_speed) * ease;
		m_from += (m_scene.from - m_from) * ease;
		m_leaves += (std::clamp(m_scene.leaves, 0.0f, 1.0f) - m_leaves) * ease;
		m_open += (std::clamp(m_scene.open, 0.0f, 1.0f) - m_open) * ease;
		m_density += (std::max(0.0f, m_scene.density) - m_density) * ease;
		gusts(dt);

		const Wind &w = m_def.wind;
		const float swell = 1.0f + w.gust * (2.0f * m_gust - 1.0f); // the gust now: under 1 a lull, over a gust
		const float speed = m_speed * swell;
		const float air = std::sqrt(std::clamp(m_density / EARTH, 0.0f, 4.0f)); // thin air carries less
		float corner = w.dull + (w.bright - w.dull) * std::clamp(speed / 20.0f, 0.0f, 1.5f);
		corner = w.sheltered + (corner - w.sheltered) * m_open;
		// white noise through a low-pass keeps about this share of its power: put back, so level is level
		const float kept = 1.0f / (0.577f * std::sqrt(2.0f * corner / float(m_rate)));
		const float amplitude = decibels(w.level) * (speed / 10.0f) * fade(m_speed, w.calm) *
				decibels(w.shelter * (1.0f - m_open)) * air * kept;
		const float f = coefficient(corner, m_rate), q = 1.0f - 0.85f * std::clamp(w.howl, 0.0f, 1.0f);
		const float side = std::sin(m_from) * 0.5f; // a wind from the left is heard more on the left
		const float gl = std::sqrt(0.5f * (1.0f + side)), gr = std::sqrt(0.5f * (1.0f - side));

		// leaves: how many begin in this chunk, by leaves and wind (each a chance, so it's never a metronome)
		const Leaves &l = m_def.leaves;
		const float stir = std::max(0.0f, speed - l.still) / 10.0f;
		float due = l.rate * m_leaves * std::pow(stir, 1.5f) * air * dt;
		while (due > 0 && m_rustles.size() < MOST) {
			if (uniform() < due) {
				const float u = uniform();
				m_rustles.push_back({0, l.length * (0.5f + uniform()), decibels(l.level) * (0.3f + 0.7f * uniform()) *
						std::min(swell, 1.6f) * air, 2.0f * uniform() - 1.0f,
						coefficient(l.low * std::pow(l.high / l.low, u), m_rate), 0, 0});
			}
			due -= 1.0f;
		}

		const std::size_t end = std::min(frames, start + CHUNK);
		for (std::size_t i = start; i < end; i++) {
			const float a = amplitude > 0 ? amplitude * (m_left.low + w.howl * m_left.band) : 0;
			const float b = amplitude > 0 ? amplitude * (m_right.low + w.howl * m_right.band) : 0;
			for (auto [svf, x] : {std::pair{&m_left, noise()}, std::pair{&m_right, noise()}}) {
				svf->low += f * svf->band;
				svf->band += f * (x - svf->low - q * svf->band);
			}
			float rl = 0, rr = 0;
			const float rustle = rustles(rl, rr);
			const float left = std::tanh(gl * (0.75f * a + 0.25f * b) + rl);
			const float right = std::tanh(gr * (0.25f * a + 0.75f * b) + rr);
			out[2 * i] = left;
			out[2 * i + 1] = right;
			windSq += 0.5 * (double(a) * a + double(b) * b);
			leavesSq += double(rustle) * rustle;
			totalSq += 0.5 * (double(left) * left + double(right) * right);
		}
	}
	m_heard = {loudness(windSq, frames), loudness(leavesSq, frames), loudness(totalSq, frames)};
}

// The gusts: now and then a new swell to head for, eased toward
void Bed::gusts(float dt)
{
	const float often = std::max(0.01f, m_def.wind.gusting);
	m_untilGust -= dt;
	if (m_untilGust <= 0) {
		m_gustTo = uniform();
		m_untilGust = (0.5f + uniform()) / often;
	}
	m_gust += (m_gustTo - m_gust) * std::min(1.0f, dt * often * 2.5f);
}

// Every rustle sounding, a frame on: summed into left and right; returns their sum, alone, for its loudness
float Bed::rustles(float &left, float &right)
{
	const float dt = 1.0f / float(m_rate);
	float sum = 0;
	for (Rustle &r : m_rustles) {
		r.low += r.f * r.band;
		r.band += r.f * (noise() - r.low - 0.7f * r.band);
		// a quick rise, then a fall over the rest
		const float env = r.age < 0.003f ? r.age / 0.003f : std::exp(-(r.age - 0.003f) * 3.0f / r.length);
		const float s = 3.0f * r.band * env * r.gain;
		left += s * std::sqrt(0.5f * (1.0f - r.pan));
		right += s * std::sqrt(0.5f * (1.0f + r.pan));
		sum += s;
		r.age += dt;
	}
	std::erase_if(m_rustles, [](const Rustle &r) { return r.age > r.length; });
	return sum;
}

float Bed::noise()
{
	return 2.0f * uniform() - 1.0f;
}

float Bed::uniform()
{
	// xorshift32: cheap, and the same on every machine
	m_random ^= m_random << 13;
	m_random ^= m_random >> 17;
	m_random ^= m_random << 5;
	return float(m_random >> 8) / float(1u << 24);
}

Def read(const std::string &text, const std::string &where)
{
	Json::Value root;
	std::string why;
	const std::unique_ptr<Json::CharReader> reader(Json::CharReaderBuilder().newCharReader());
	if (!reader->parse(text.data(), text.data() + text.size(), &root, &why))
		throw SoundError(where + ": isn't JSON: " + why);
	fields::only(root, {"version", "note", "wind", "leaves"}, where);
	if (fields::number(root, "version", where) != 1)
		throw SoundError(where + ": version isn't 1");
	return Def{read::wind(fields::field(root, "wind", where), where + ": wind"),
			read::leaves(fields::field(root, "leaves", where), where + ": leaves")};
}

std::string write(const Def &def)
{
	Json::Value root;
	root["version"] = 1;
	root["note"] = NOTE;
	const Wind &w = def.wind;
	Json::Value &wind = root["wind"];
	wind["level"] = w.level;
	wind["calm"] = w.calm;
	wind["dull"] = w.dull;
	wind["bright"] = w.bright;
	wind["howl"] = w.howl;
	wind["gust"] = w.gust;
	wind["gusting"] = w.gusting;
	wind["sheltered"] = w.sheltered;
	wind["shelter"] = w.shelter;
	const Leaves &l = def.leaves;
	Json::Value &leaves = root["leaves"];
	leaves["level"] = l.level;
	leaves["rate"] = l.rate;
	leaves["length"] = l.length;
	leaves["low"] = l.low;
	leaves["high"] = l.high;
	leaves["still"] = l.still;
	Json::StreamWriterBuilder writer;
	writer["indentation"] = "\t";
	writer["precision"] = 4;
	return Json::writeString(writer, root) + "\n";
}

namespace {

float loudness(double sumSquares, std::size_t n)
{
	if (n == 0 || sumSquares <= 0)
		return -120;
	return std::max(-120.0f, float(10.0 * std::log10(sumSquares / double(n))));
}

float fade(float v, float from)
{
	const float t = std::clamp((v - from) / std::max(from, 0.01f), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

float coefficient(float hz, int rate)
{
	return 2.0f * std::sin(PI * std::min(hz, float(rate) / 6.0f) / float(rate));
}

Wind read::wind(const Json::Value &v, const std::string &at)
{
	using fields::within;
	fields::only(v, {"level", "calm", "dull", "bright", "howl", "gust", "gusting", "sheltered", "shelter"}, at);
	Wind w{within(v, "level", -80, 0, at), within(v, "calm", 0, 20, at), within(v, "dull", 20, 8000, at),
			within(v, "bright", 20, 16000, at), within(v, "howl", 0, 1, at), within(v, "gust", 0, 1, at),
			within(v, "gusting", 0.01f, 5, at), within(v, "sheltered", 20, 8000, at), within(v, "shelter", -80, 0, at)};
	if (w.bright < w.dull)
		throw SoundError(at + ": bright is below dull");
	return w;
}

Leaves read::leaves(const Json::Value &v, const std::string &at)
{
	using fields::within;
	fields::only(v, {"level", "rate", "length", "low", "high", "still"}, at);
	Leaves l{within(v, "level", -80, 0, at), within(v, "rate", 0, 2000, at), within(v, "length", 0.002f, 1, at),
			within(v, "low", 20, 16000, at), within(v, "high", 20, 16000, at), within(v, "still", 0, 20, at)};
	if (l.high < l.low)
		throw SoundError(at + ": high is below low");
	return l;
}

} // namespace

} // namespace sound::bed
