// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/headless/senses/happened.h"
#include <json/json.h>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Client;
class Hearing;
class ISoundManager;
class NodeDefManager;

namespace headless {

/*
	A body's ears (sprint 210). What the server plays reaches it as a player's client has it, and is kept a step for /sounds.
	With `/hearing` in its fit it's also played, with its own steps and the place's echoes, as the game plays them (Hearing),
	into a sound device nobody hears (OpenAL's loopback): two channels, as they'd reach each ear, a WAV at a time in a ring
	of files, as the eye's pictures are.
*/
class Ears
{
public:
	static constexpr int RATE = 48000; // samples a second

	struct Opts
	{
		std::string dir;   // where its stretches of sound go
		float rate;        // stretches a second
	};
	Ears();
	~Ears();

	// What the client speaks to: before it's made, and for as long as it lives.
	ISoundManager &heard();
	// Once the content's known: it hears in stereo. Throws BaseException where there's no OpenAL to do it with.
	void open(const Opts &o, const NodeDefManager &nodes);
	Json::Value declared() const;

	// What was played since the last step.
	std::vector<Sound> take();
	// A step of `dt` (s), looking `yaw` and `pitch` (degrees): the stretch of sound that's just been, once there's a whole one.
	std::optional<Json::Value> listen(Client &client, unsigned long long now, float dt, float yaw, float pitch);

private:
	class Listening; // the sound manager
	std::string keep(const std::vector<short> &samples);

	std::unique_ptr<Listening> m_heard;
	std::unique_ptr<Hearing> m_hearing; // none: words only
	std::string m_dir;
	std::vector<short> m_samples; // of the stretch so far
	size_t m_whole = 0;           // samples a stretch is
	float m_rate = 0;
	double m_owed = 0;            // s not yet rendered
	unsigned m_kept = 0;
};

} // namespace headless
