// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "src/client/app/output/sound/device.h"
#include <utility>
#include <vector>

namespace audio {

namespace {
#if TERRA_EFX
std::optional<Efx> loadEfx(ALCdevice *device);
#endif
} // namespace

Device Device::open(Opts o)
{
	ALCdevice *device = alcOpenDevice(nullptr);
	if (!device)
		throw AudioError("no sound device could be opened");
	std::vector<ALCint> attributes;
#ifdef ALC_HRTF_SOFT
	if (o.hrtf != Hrtf::AUTO && alcIsExtensionPresent(device, "ALC_SOFT_HRTF"))
		attributes.insert(attributes.end(), {ALC_HRTF_SOFT, o.hrtf == Hrtf::ON ? ALC_TRUE : ALC_FALSE});
#endif
	attributes.push_back(0);
	ALCcontext *context = alcCreateContext(device, attributes.data());
	if (!context || !alcMakeContextCurrent(context)) {
		if (context)
			alcDestroyContext(context);
		alcCloseDevice(device);
		throw AudioError("the sound device opened, but OpenAL couldn't make a context on it");
	}
	return Device(device, context);
}

Device::Device(ALCdevice *device, ALCcontext *context) :
	m_device(device),
	m_context(context)
{
	const ALCchar *name = alcGetString(device, ALC_DEVICE_SPECIFIER);
	m_name = name ? name : "?";
	// distance in nodes (a metre each), falling as 1/d past a metre; no Doppler shift yet
	alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);
	alSpeedOfSound(343.3f);
	alDopplerFactor(0.0f);
#if TERRA_EFX
	m_efx = loadEfx(device);
#endif
#ifdef ALC_HRTF_SOFT
	ALCint hrtf = ALC_FALSE;
	if (alcIsExtensionPresent(device, "ALC_SOFT_HRTF"))
		alcGetIntegerv(device, ALC_HRTF_SOFT, 1, &hrtf);
	m_hrtf = hrtf == ALC_TRUE;
#endif
	check("setting the device up");
}

Device::Device(Device &&o) noexcept :
	m_device(std::exchange(o.m_device, nullptr)),
	m_context(std::exchange(o.m_context, nullptr)),
	m_efx(o.m_efx),
	m_hrtf(o.m_hrtf),
	m_name(std::move(o.m_name))
{}

Device::~Device()
{
	if (!m_context)
		return;
	alcMakeContextCurrent(nullptr);
	alcDestroyContext(m_context);
	alcCloseDevice(m_device);
}

void check(const char *what)
{
	const ALenum e = alGetError();
	if (e != AL_NO_ERROR)
		throw AudioError(std::string("OpenAL failed ") + what + ": " + (alGetString(e) ? alGetString(e) : "?"));
}

namespace {

#if TERRA_EFX
template <typename F>
F load(const char *name)
{
	return reinterpret_cast<F>(alGetProcAddress(name)); // (OpenAL hands every extension call back as a void *)
}

std::optional<Efx> loadEfx(ALCdevice *device)
{
	if (!alcIsExtensionPresent(device, "ALC_EXT_EFX"))
		return std::nullopt;
	const Efx e{load<LPALGENFILTERS>("alGenFilters"), load<LPALDELETEFILTERS>("alDeleteFilters"),
			load<LPALFILTERI>("alFilteri"), load<LPALFILTERF>("alFilterf"), load<LPALGENEFFECTS>("alGenEffects"),
			load<LPALDELETEEFFECTS>("alDeleteEffects"), load<LPALEFFECTI>("alEffecti"), load<LPALEFFECTF>("alEffectf"),
			load<LPALGENAUXILIARYEFFECTSLOTS>("alGenAuxiliaryEffectSlots"),
			load<LPALDELETEAUXILIARYEFFECTSLOTS>("alDeleteAuxiliaryEffectSlots"),
			load<LPALAUXILIARYEFFECTSLOTI>("alAuxiliaryEffectSloti")};
	if (!(e.genFilters && e.deleteFilters && e.filteri && e.filterf && e.genEffects && e.deleteEffects && e.effecti &&
				e.effectf && e.genSlots && e.deleteSlots && e.sloti))
		return std::nullopt;
	return e;
}
#endif

} // namespace

} // namespace audio
