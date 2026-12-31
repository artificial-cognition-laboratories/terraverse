// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/audio.h"
#include "library/render/sound/sound.h"
#include "src/engine/platform/settings/settings.h"
#include "src/engine/platform/system/log.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace audio {

namespace {
constexpr int VOICES = 48;
// TEMP (2026-12-11): sea-level air everywhere until step 8 reads the atmosphere where the listener stands.
constexpr sound::medium::Medium AIR{1.225f, false};
std::unique_ptr<Reverb> reverbOn(const Device &device);
// The store's beds.json. Throws sound::SoundError.
sound::bed::Def readBed(const std::string &store);
float decibels(float db) { return std::pow(10.0f, db / 20.0f); }
} // namespace

Volume Volume::of(const Settings &settings, bool focused)
{
	if (settings.getBool("mute_sound"))
		return {0, 0};
	float master = std::clamp(settings.getFloat("sound_volume"), 0.0f, 1.0f);
	if (!focused)
		master *= std::clamp(settings.getFloat("sound_volume_unfocused"), 0.0f, 1.0f);
	return {master, std::clamp(settings.getFloat("effects_volume"), 0.0f, 1.0f)};
}

Hrtf hrtfOf(const Settings &settings)
{
	const std::string v = settings.get("sound_hrtf");
	if (v == "auto")
		return Hrtf::AUTO;
	if (v == "on")
		return Hrtf::ON;
	if (v == "off")
		return Hrtf::OFF;
	throw AudioError("sound_hrtf is \"" + v + "\": it's auto, on or off");
}

std::unique_ptr<Audio> Audio::boot(Opts o)
{
	Device device = Device::open({.hrtf = o.hrtf, .into = o.into});
	Bank bank = Bank::load(o.store);
	const sound::bed::Def bed = readBed(o.store);
	infostream << "Audio: " << device.name() << (device.efx() ? ", with effects" : ", no EFX: heard unfiltered")
			<< (device.hrtf() ? ", shaped for a head (HRTF)" : "") << "; " << bank.catalogue().sets().size()
			<< " sound sets, " << bank.bytes() / 1024 << " KB" << std::endl;
	if (!device.efx())
		warningstream << "Audio: the sound device has no EFX: nothing will be muffled or echo" << std::endl;
	return std::unique_ptr<Audio>(new Audio(std::move(device), std::move(bank), bed));
}

Audio::Audio(Device device, Bank bank, const sound::bed::Def &bed) :
	m_device(std::move(device)),
	m_bank(std::move(bank)),
	m_reverb(reverbOn(m_device)),
	m_voices({/* device */ m_device, /* count */ VOICES, /* send */ m_reverb ? m_reverb->slot() : 0}),
	m_picker({/* seed */ static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count())}),
	m_bed({.def = bed, .seed = static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count())})
{}

void Audio::surroundings(const sound::space::Echo &echo)
{
	if (m_reverb)
		m_reverb->toward(echo);
}

void Audio::listen(const Listener &l, float dtime)
{
	if (m_reverb)
		m_reverb->step(dtime);
	m_ear = l.at;
	m_bed.feed();
	// right-handed: x mirrored (as each voice's place is)
	const ALfloat orientation[6] = {-l.facing.X, l.facing.Y, l.facing.Z, -l.up.X, l.up.Y, l.up.Z};
	alListener3f(AL_POSITION, -l.at.X, l.at.Y, l.at.Z);
	alListener3f(AL_VELOCITY, -l.velocity.X, l.velocity.Y, l.velocity.Z);
	alListenerfv(AL_ORIENTATION, orientation);
}

void Audio::volume(const Volume &v)
{
	alListenerf(AL_GAIN, v.master);
	m_effects = v.effects;
	m_bed.gain(v.effects);
}

void Audio::pause(bool paused)
{
	m_voices.pause(paused);
	m_bed.pause(paused);
}

Audio::Played Audio::play(const Play &p)
{
	const sound::Set *set = m_bank.catalogue().find(p.event, p.matter, p.force);
	if (!set) {
		const std::string what = std::string(p.event) + " on " + std::string(sound::name(p.matter.hold));
		if (m_unheard.insert(what).second)
			warningstream << "Audio: the sound store has nothing for a " << what << " (bun sweep:sound)" << std::endl;
		return {nullptr, nullptr};
	}
	const sound::Grain &grain = m_picker.next(*set);
	const float distance = (p.at - m_ear).getLength();
	const sound::medium::Path path = p.own ? sound::medium::Path::BODY : sound::medium::Path::AIR;
	// shaped against the take it is: a hard step played from the hard takes is as recorded
	sound::Voice voice = sound::shape::grain(*set->matter, p.matter, p.force / set->force) *
			sound::medium::through(AIR, distance, path) * m_picker.vary();
	voice.gain *= m_effects * decibels(set->gain);
	voice.pitch *= set->pitch;
	m_voices.start({/* buffer */ m_bank.buffer(grain), /* at */ p.at, /* voice */ voice});
	return {set, &grain};
}

void Audio::bed(const sound::bed::Scene &scene)
{
	m_bed.bed.scene(scene);
}

void Audio::bed(const sound::bed::Def &def)
{
	m_bed.bed.def(def);
}

sound::bed::Heard Audio::bedHeard() const
{
	return m_bed.bed.heard();
}

void Audio::tune(std::string_view event, std::string_view name, float gain, float pitch)
{
	m_bank.tune(event, name, gain, pitch);
}

void Audio::media(const std::string &file, const std::string &group, const std::string &bytes)
{
	m_bank.media(file, bytes);
	sound::Set &set = m_mods[group];
	set.event = "mod";
	set.name = group;
	set.force = 1;
	for (const sound::Grain &g : set.grains)
		if (g.file == file)
			return; // (sent again: a reconnect)
	set.grains.push_back({/* file */ file, /* seconds */ 0, /* peak */ 0});
}

void Audio::cue(const Cue &c)
{
	const auto it = m_mods.find(c.group);
	// a name with a slash is the store's own set (hurt/zombie: a creature's), played with its tuning
	const size_t slash = c.group.find('/');
	const sound::Set *stored = it == m_mods.end() && slash != std::string_view::npos
			? m_bank.catalogue().named(c.group.substr(0, slash), c.group.substr(slash + 1)) : nullptr;
	if (stored) {
		const sound::Grain &grain = m_picker.next(*stored);
		sound::Voice voice = sound::medium::through(AIR, (c.at - m_ear).getLength(), sound::medium::Path::AIR) * m_picker.vary();
		voice.gain *= m_effects * c.gain * decibels(stored->gain);
		voice.pitch *= c.pitch * stored->pitch;
		m_voices.start({/* buffer */ m_bank.buffer(grain), /* at */ c.at, /* voice */ voice});
		return;
	}
	if (it == m_mods.end()) {
		if (m_unheard.insert(std::string(c.group)).second)
			warningstream << "Audio: no take of the sound " << c.group << " was sent (a mod's assets/sounds)" << std::endl;
		return;
	}
	const sound::Grain &grain = m_picker.next(it->second);
	const v3f at = c.own ? m_ear : c.at;
	sound::Voice voice = sound::medium::through(AIR, (at - m_ear).getLength(),
			c.own ? sound::medium::Path::BODY : sound::medium::Path::AIR) * m_picker.vary();
	voice.gain *= m_effects * c.gain;
	voice.pitch *= c.pitch;
	m_voices.start({/* buffer */ m_bank.media(grain.file), /* at */ at, /* voice */ voice});
}

void Audio::audition(const Audition &a)
{
	const ALuint buffer = a.stored ? m_bank.stored(a.file) : m_bank.loose(a.file);
	sound::Voice voice = sound::medium::through(AIR, (a.at - m_ear).getLength(), sound::medium::Path::AIR) * a.voice;
	voice.gain *= m_effects;
	m_voices.start({/* buffer */ buffer, /* at */ a.at, /* voice */ voice});
}

namespace {

sound::bed::Def readBed(const std::string &store)
{
	const std::filesystem::path path = std::filesystem::path(store) / "beds.json";
	std::ifstream in(path);
	if (!in)
		throw sound::SoundError(path.string() + ": can't be read");
	std::stringstream text;
	text << in.rdbuf();
	return sound::bed::read(text.str(), path.string());
}

std::unique_ptr<Reverb> reverbOn(const Device &device)
{
#if TERRA_EFX
	if (const Efx *efx = device.efx())
		return std::make_unique<Reverb>(Reverb::Opts{/* efx */ *efx});
#endif
	return nullptr;
}

} // namespace

} // namespace audio
