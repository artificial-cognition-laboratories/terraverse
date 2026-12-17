// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/audio.h"
#include "library/render/sound/voice.h"
#include "src/shared/platform/settings/settings.h"
#include "src/shared/platform/system/log.h"
#include <algorithm>
#include <chrono>

namespace audio {

namespace {
constexpr int VOICES = 48;
// TEMP (2026-12-11): sea-level air everywhere until step 8 reads the atmosphere where the listener stands.
constexpr sound::medium::Medium AIR{1.225f, false};
std::unique_ptr<Reverb> reverbOn(const Device &device);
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
	Device device = Device::open({/* hrtf */ o.hrtf});
	Bank bank = Bank::load(o.store);
	infostream << "Audio: " << device.name() << (device.efx() ? ", with effects" : ", no EFX: heard unfiltered")
			<< (device.hrtf() ? ", shaped for a head (HRTF)" : "") << "; " << bank.catalogue().sets().size()
			<< " sound sets, " << bank.bytes() / 1024 << " KB" << std::endl;
	if (!device.efx())
		warningstream << "Audio: the sound device has no EFX: nothing will be muffled or echo" << std::endl;
	return std::unique_ptr<Audio>(new Audio(std::move(device), std::move(bank)));
}

Audio::Audio(Device device, Bank bank) :
	m_device(std::move(device)),
	m_bank(std::move(bank)),
	m_reverb(reverbOn(m_device)),
	m_voices({/* device */ m_device, /* count */ VOICES, /* send */ m_reverb ? m_reverb->slot() : 0}),
	m_picker({/* seed */ static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count())})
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
}

void Audio::pause(bool paused)
{
	m_voices.pause(paused);
}

void Audio::play(const Play &p)
{
	const sound::Set *set = m_bank.catalogue().find(p.event, p.matter, p.force);
	if (!set) {
		const std::string what = std::string(p.event) + " on " + std::string(sound::name(p.matter.hold));
		if (m_unheard.insert(what).second)
			warningstream << "Audio: the sound store has nothing for a " << what << " (bun sweep:sound)" << std::endl;
		return;
	}
	const sound::Grain &grain = m_picker.next(*set);
	const float distance = (p.at - m_ear).getLength();
	const sound::medium::Path path = p.own ? sound::medium::Path::BODY : sound::medium::Path::AIR;
	// shaped against the take it is: a hard step played from the hard takes is as recorded
	sound::Voice voice = sound::shape::grain(set->matter, p.matter, p.force / set->force) *
			sound::medium::through(AIR, distance, path) * m_picker.vary();
	voice.gain *= m_effects;
	m_voices.start({/* buffer */ m_bank.buffer(grain), /* at */ p.at, /* voice */ voice});
}

namespace {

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
