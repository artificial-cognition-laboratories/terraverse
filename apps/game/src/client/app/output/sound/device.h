// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "src/client/app/output/sound/al.h"
#include <optional>
#include <stdexcept>
#include <string>

namespace audio {

// The sound device can't be opened, or a sound can't be made: what failed, and OpenAL's reason.
struct AudioError : std::runtime_error
{
	using std::runtime_error::runtime_error;
};

#if TERRA_EFX
// OpenAL's effects extension: the calls a voice's filter and the surroundings' reverb are made with, loaded at open.
struct Efx
{
	LPALGENFILTERS genFilters;
	LPALDELETEFILTERS deleteFilters;
	LPALFILTERI filteri;
	LPALFILTERF filterf;
	LPALGENEFFECTS genEffects;
	LPALDELETEEFFECTS deleteEffects;
	LPALEFFECTI effecti;
	LPALEFFECTF effectf;
	LPALGENAUXILIARYEFFECTSLOTS genSlots;
	LPALDELETEAUXILIARYEFFECTSLOTS deleteSlots;
	LPALAUXILIARYEFFECTSLOTI sloti;
};
#else
struct Efx {};
#endif

// Sound shaped for a head (HRTF): above from below and ahead from behind, on headphones. Auto leaves it to OpenAL
// Soft, which uses it for headphones and not for speakers (where it'd colour everything).
enum class Hrtf { AUTO, ON, OFF };

// Where the sound goes: the system's default output, or nowhere, to be asked for as samples (Device::render), so many a
// second: what a body with no window hears by (sprint 210).
struct Into
{
	std::optional<int> loopback;
};

/*
	The OpenAL device and its context, current while it lives, and EFX where the device has it. One at a time:
	OpenAL's current context is the process's.
*/
class Device
{
public:
	struct Opts
	{
		Hrtf hrtf;
		Into into;
	};
	// The system's default output, or none (Into). Throws AudioError.
	static Device open(Opts o);
	Device(Device &&o) noexcept;
	Device &operator=(Device &&) = delete;
	Device(const Device &) = delete;
	~Device();

	// Its effects (EFX), or none: then a voice is heard as recorded, never muffled, and nothing echoes.
	const Efx *efx() const { return m_efx ? &*m_efx : nullptr; }
	// Whether sound's shaped for a head now (Hrtf: what OpenAL decided, on auto).
	bool hrtf() const { return m_hrtf; }
	// The next `frames` of what's playing, left and right in turn, for a device that's a loopback. Throws AudioError.
	void render(short *out, int frames) const;
	// What it is, for the log.
	const std::string &name() const { return m_name; }

private:
	Device(ALCdevice *device, ALCcontext *context);
	ALCdevice *m_device;
	ALCcontext *m_context;
	std::optional<Efx> m_efx;
	bool m_hrtf = false;
	std::string m_name;
};

// Throws AudioError if OpenAL has an error waiting, naming `what` was being done.
void check(const char *what);

} // namespace audio
