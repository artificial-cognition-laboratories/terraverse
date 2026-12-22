// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace Json { class Value; }

/*
	The bed (planning/sprint-189-sound-lab.md): what's always there under the world's sounds, wind and leaves,
	synthesized as it plays rather than recorded, so it follows the world: the wind's speed and where it comes from,
	the leaves around, how much of the sky is open. What wind and leaves sound like is data (Def, the store's
	beds.json, tuned by ear in the sound lab); what shapes them each moment is a Scene.
*/
namespace sound::bed {

// What wind sounds like.
struct Wind
{
	float level = -26;      // dB (full scale) at 10 m/s in the open: amplitude follows speed, energy its square
	float calm = 1.5f;      // m/s: below about this, still air (it fades in over the next as much again)
	float dull = 220;       // Hz: its colour (a low-pass's corner) in a light air
	float bright = 1600;    // Hz: its colour at 20 m/s (gusting higher, brighter still)
	float howl = 0.35f;     // 0..1: how much of a resonance at the corner it has (air round edges, a hollow moan)
	float gust = 0.45f;     // 0..1: how deep the gusts swell
	float gusting = 0.18f;  // Hz: how often a new gust comes
	float sheltered = 160;  // Hz: its corner heard from fully sheltered (a cave, a room: only the low rumble)
	float shelter = -14;    // dB fully sheltered
};

// What leaves sound like: many small rustles.
struct Leaves
{
	float level = -30;      // dB (full scale) of a rustle, among full leaves at 10 m/s
	float rate = 90;        // rustles a second, among full leaves at 10 m/s (more as the wind's speed to the 1.5)
	float length = 0.04f;   // s a rustle lasts, about (half to half again)
	float low = 2200;       // Hz: the dullest a rustle is
	float high = 7500;      // Hz: the brightest
	float still = 0.6f;     // m/s: below about this, leaves don't stir
};

struct Def
{
	Wind wind;
	Leaves leaves;
};

// A store's beds.json. Throws SoundError naming `where`.
Def read(const std::string &text, const std::string &where);
// As beds.json has it.
std::string write(const Def &def);

// What shapes the bed this moment.
struct Scene
{
	float wind = 0;    // m/s where the listener is
	float from = 0;    // radians: where it comes from, about the listener; 0 ahead, a quarter turn their left
	float leaves = 0;  // 0..1: leaves around (the rays that met foliage, the nearer counting more)
	float open = 1;    // 0..1: how much of the sky's open to them (0 deep in a cave)
	float density = 1.225f; // kg/m³ of the air: thin air carries less, a vacuum nothing
};

// How loud it came out, for readouts and tests.
struct Heard
{
	float wind;   // dBFS, RMS, of the wind alone
	float leaves; // of the leaves alone
	float total;
};

/*
	The bed being played: stereo samples, rendered as they're wanted. Scene changes ease in (a gust in the data
	never clicks). The same seed and the same scenes, the same samples.
*/
class Bed
{
public:
	struct Opts
	{
		Def def;
		int rate;           // samples a second
		std::uint32_t seed;
	};
	explicit Bed(Opts o);

	void def(const Def &d) { m_def = d; }
	// What shapes it now: eased in from what it was, the first straight away.
	void scene(const Scene &s);
	// The next frames, interleaved left and right: out.size() / 2 of them.
	void render(std::span<float> out);
	// How loud the last render was.
	Heard heard() const { return m_heard; }

private:
	// One rustle sounding.
	struct Rustle
	{
		float age, length;   // s
		float gain, pan;     // pan -1 left to 1 right
		float f;             // the filter's coefficient for its frequency
		float low, band;     // its filter's state
	};
	// A two-pole state-variable filter's state.
	struct Svf
	{
		float low = 0, band = 0;
	};
	float noise();
	float uniform();
	void gusts(float dt);
	float wind(Svf &svf, float corner, float q);
	float rustles(float &left, float &right);

	Def m_def;
	Scene m_scene;
	int m_rate;
	std::uint32_t m_random;
	// eased toward the scene
	float m_speed = 0, m_from = 0, m_leaves = 0, m_open = 1, m_density = 1.225f;
	float m_gust = 0, m_gustTo = 0, m_untilGust = 0; // the swell now, where it's going, s till the next
	Svf m_left, m_right;
	std::vector<Rustle> m_rustles;
	Heard m_heard{-120, -120, -120};
	bool m_placed = false; // a scene's been given
};

} // namespace sound::bed
