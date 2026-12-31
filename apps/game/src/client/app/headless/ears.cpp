// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/headless/ears.h"
#include "src/client/app/output/sound/sound.h"
#include "src/client/world/objects/content_cao.h"
#include "src/client/world/objects/localplayer.h"
#include "src/client/world/player/figure.h"
#include "src/client/world/session/client.h"
#include "src/client/world/session/clientenvironment.h"
#include "src/engine/build/define/content/sound_spec.h"
#include "src/engine/platform/base/constants.h"
#include "src/engine/platform/base/exceptions.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/filesys.h"
#include "src/engine/platform/system/porting.h"
#if USE_SOUND
	#include "src/client/app/output/sound/media_sounds.h"
	#include "src/client/world/player/hearing.h"
#endif
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace headless {

namespace {

constexpr int CHANNELS = 2;
constexpr unsigned RING = 32; // files, the oldest written over
constexpr float RAD = 0.01745329f;

// A WAV's header, for so many bytes of samples after it.
std::string header(uint32_t bytes)
{
	std::string h(44, '\0');
	const auto put = [&h](size_t at, uint32_t v, size_t n) {
		for (size_t i = 0; i < n; i++)
			h[at + i] = (char)(v >> (8 * i) & 0xff);
	};
	std::memcpy(&h[0], "RIFF", 4);
	put(4, 36 + bytes, 4);
	std::memcpy(&h[8], "WAVEfmt ", 8);
	put(16, 16, 4);
	put(20, 1, 2); // whole numbers
	put(22, CHANNELS, 2);
	put(24, Ears::RATE, 4);
	put(28, Ears::RATE * CHANNELS * 2, 4);
	put(32, CHANNELS * 2, 2);
	put(34, 16, 2);
	std::memcpy(&h[36], "data", 4);
	put(40, bytes, 4);
	return h;
}

} // namespace

// The client's sounds as they're played: kept, and passed to what plays them, once something does.
class Ears::Listening final : public ISoundManager
{
public:
	std::vector<Sound> sounds;
	std::unique_ptr<ISoundManager> plays = std::make_unique<DummySoundManager>();
	// what was sent before there was anything to play it: kept only till then
	std::vector<std::pair<std::string, std::string>> data, groups;
	bool waits = true;

	void step(f32 dtime) override { plays->step(dtime); }
	void pauseAll() override {}
	void resumeAll() override {}
	void updateListener(const v3f &, const v3f &, const v3f &, const v3f &) override {}
	void setListenerGain(f32) override {}
	bool loadSoundFile(const std::string &, const std::string &) override { return false; }
	bool loadSoundData(const std::string &name, std::string &&filedata) override
	{
		if (waits)
			data.emplace_back(name, std::move(filedata));
		return true;
	}
	void addSoundToGroup(const std::string &sound, const std::string &group) override
	{
		if (waits)
			groups.emplace_back(sound, group);
	}
	void playSound(sound_handle_t id, const SoundSpec &spec) override
	{
		sounds.push_back({ .name = spec.name, .loud = spec.gain });
		plays->playSound(0, spec);
		reportRemovedSound(id); // (one-shots: MediaSounds)
	}
	void playSoundAt(sound_handle_t id, const SoundSpec &spec, const v3f &pos, const v3f &vel) override
	{
		sounds.push_back({ .name = spec.name, .at = pos, .loud = spec.gain });
		plays->playSoundAt(0, spec, pos, vel);
		reportRemovedSound(id);
	}
	void stopSound(sound_handle_t) override {}
	void fadeSound(sound_handle_t, f32, f32) override {}
	void updateSoundPosVel(sound_handle_t, const v3f &, const v3f &) override {}
	void printPlayingSounds() override {}
};

Ears::Ears() : m_heard(std::make_unique<Listening>()) {}

Ears::~Ears()
{
	m_heard->plays = std::make_unique<DummySoundManager>(); // (it plays on the hearing's audio)
	m_hearing.reset();
	if (!m_dir.empty())
		fs::RecursiveDelete(m_dir);
}

ISoundManager &Ears::heard() { return *m_heard; }

std::vector<Sound> Ears::take()
{
	std::vector<Sound> out;
	out.swap(m_heard->sounds);
	return out;
}

void Ears::open(const Opts &o, const NodeDefManager &nodes)
{
#if USE_SOUND
	const std::string store = porting::path_share + DIR_DELIM "games" DIR_DELIM + g_settings->get("game_id") + DIR_DELIM "sound";
	try {
		m_hearing = Hearing::boot({ .store = store, .hrtf = audio::Hrtf::ON, .nodes = nodes, .into = audio::Into{ .loopback = RATE } });
	} catch (const std::runtime_error &e) {
		throw BaseException(std::string("body: it can't be given /hearing: ") + e.what());
	}
	m_heard->plays = std::make_unique<MediaSounds>(MediaSounds::Opts{ .audio = m_hearing->audio.get() });
	for (auto &[name, bytes] : m_heard->data)
		m_heard->plays->loadSoundData(name, std::move(bytes));
	for (const auto &[sound, group] : m_heard->groups)
		m_heard->plays->addSoundToGroup(sound, group);
	m_dir = o.dir;
	m_rate = o.rate;
	m_whole = (size_t)std::lround(RATE / o.rate) * CHANNELS;
	if (!fs::CreateAllDirs(m_dir))
		throw BaseException("body: can't make " + m_dir + " for what it hears");
#else
	(void)o;
	(void)nodes;
	throw BaseException("body: it can't be given /hearing: this engine was built without sound");
#endif
	m_heard->waits = false;
	m_heard->data.clear();
	m_heard->groups.clear();
}

Json::Value Ears::declared() const
{
	Json::Value s;
	s["channel"] = "/hearing";
	s["kind"] = "audio";
	s["frame"] = "head";
	s["profile"] = "axon/stereo"; // left, then right
	s["sampleRate"] = RATE;
	s["channels"] = CHANNELS;
	s["rate"] = m_rate;
	return s;
}

std::optional<Json::Value> Ears::listen(Client &client, unsigned long long now, float dt, float yaw, float pitch)
{
#if USE_SOUND
	if (!m_hearing)
		return std::nullopt;
	LocalPlayer &player = *client.getEnv().getLocalPlayer();
	const float y = yaw * RAD, p = pitch * RAD;
	const v3f facing(-std::sin(y) * std::cos(p), -std::sin(p), std::cos(y) * std::cos(p)), up(-std::sin(y) * std::sin(p), std::cos(p), std::cos(y) * std::sin(p));
	const bool figured = player.getCAO() && player.getCAO()->figure();
	m_hearing->update({ .map = client.getEnv().getMap(), .ear = player.getEyePosition() / BS, .velocity = player.getSpeed() / BS, .facing = facing, .up = up,
			.posing = figured ? &player.getCAO()->figure()->posing() : nullptr, .feet = player.getPosition() / BS, .under = player.getFootstepNodePos(),
			.moving = player.getSpeed() / BS, .wind = client.wind(), .volume = { .master = 1, .effects = 1 }, .dtime = dt });
	m_owed += dt;
	const int frames = (int)(m_owed * RATE);
	m_owed -= (double)frames / RATE;
	const size_t had = m_samples.size();
	m_samples.resize(had + (size_t)frames * CHANNELS);
	m_hearing->audio->render(m_samples.data() + had, frames);
	if (m_samples.size() < m_whole)
		return std::nullopt;
	const std::vector<short> stretch(m_samples.begin(), m_samples.begin() + m_whole);
	m_samples.erase(m_samples.begin(), m_samples.begin() + m_whole);
	Json::Value reading;
	reading["ch"] = "/hearing";
	reading["at"] = Json::UInt64(now);
	reading["ref"]["uri"] = "file://" + keep(stretch);
	reading["ref"]["mime"] = "audio/wav";
	reading["ref"]["bytes"] = Json::UInt64(44 + stretch.size() * sizeof(short));
	return reading;
#else
	(void)client, (void)now, (void)dt, (void)yaw, (void)pitch;
	return std::nullopt;
#endif
}

std::string Ears::keep(const std::vector<short> &samples)
{
	const std::string path = m_dir + DIR_DELIM "hearing-" + std::to_string(m_kept++ % RING) + ".wav", partial = path + ".tmp";
	{
		std::ofstream out(partial, std::ios::binary);
		out << header((uint32_t)(samples.size() * sizeof(short)));
		out.write(reinterpret_cast<const char *>(samples.data()), (std::streamsize)(samples.size() * sizeof(short)));
		if (!out.good())
			throw BaseException("body: couldn't keep what it heard at " + path);
	}
	std::error_code renamed; // whole, then in place: a mind never meets half a file (Eye)
	std::filesystem::rename(partial, path, renamed);
	if (renamed)
		throw BaseException("body: couldn't keep what it heard at " + path);
	return path;
}

} // namespace headless
