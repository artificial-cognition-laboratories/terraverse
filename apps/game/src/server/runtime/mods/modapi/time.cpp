#include "src/server/runtime/mods/modapi/time.h"

#include "src/server/runtime/mods/sidecar/msgpack.h"
#include "src/server/runtime/clock/clock.h"

namespace modapi {

namespace {
// past this, a step is too long for physics and matter to stay honest
constexpr float RATE_MOST = 4.f;
constexpr float RATE_LEAST = 0.05f;
}

Time::Time(Opts o) :
	m_clock(o.clock),
	m_now(o.now)
{}

sidecar::Entries Time::calls()
{
	using sidecar::Args;
	using sidecar::Call;
	using sidecar::mp::Error;
	namespace answers = sidecar::answers;
	return {
		{ Call::TimeSkip, [this](const Args &a) {
			const double seconds = a.number(0);
			if (!(seconds > 0) || seconds > 1e9)
				throw Error("a skip is a number of seconds forward");
			m_clock.skip((u32)seconds);
			m_now += (u32)seconds;
			return answers::none();
		} },
		{ Call::TimePause, [this](const Args &) {
			m_paused = true;
			m_ticks = 0;
			return answers::none();
		} },
		{ Call::TimeResume, [this](const Args &) {
			m_paused = false;
			m_ticks = 0;
			return answers::none();
		} },
		{ Call::TimeStep, [this](const Args &a) {
			const s64 ticks = a.integer(0);
			if (!m_paused)
				throw sidecar::Refusal("NOT_PAUSED", "the game steps a tick at a time only while it's paused");
			if (ticks < 1 || ticks > 100000)
				throw Error("a step is a number of ticks");
			m_ticks += (u32)ticks;
			return answers::none();
		} },
		{ Call::TimeRate, [this](const Args &a) {
			const double rate = a.number(0);
			if (!(rate >= RATE_LEAST && rate <= RATE_MOST))
				throw sidecar::Refusal("ARGUMENT_INVALID", "the rate is between " + std::to_string(RATE_LEAST) +
						" and " + std::to_string(RATE_MOST) + " of real time");
			m_rate = (float)rate;
			return answers::none();
		} },
	};
}

float Time::pace(float dtime, float steplen)
{
	if (!m_paused)
		return dtime * m_rate;
	if (m_ticks == 0)
		return 0.f;
	m_ticks--;
	return steplen;
}

} // namespace modapi
