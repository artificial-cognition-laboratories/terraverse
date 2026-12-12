// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

// OpenAL as each platform ships it (sprint 163), and its effects extension (EFX) where it has one: OpenAL Soft
// does (Linux, Windows); Apple's own OpenAL doesn't, and there sound plays unfiltered (audio::Device says so).
#if defined(_WIN32)
	#include <al.h>
	#include <alc.h>
	#if __has_include(<efx.h>)
		#include <efx.h>
		#define TERRA_EFX 1
	#endif
#elif defined(__APPLE__)
	#define OPENAL_DEPRECATED
	#include <OpenAL/al.h>
	#include <OpenAL/alc.h>
#else
	#include <AL/al.h>
	#include <AL/alc.h>
	#if __has_include(<AL/efx.h>)
		#include <AL/efx.h>
		#define TERRA_EFX 1
	#endif
	#if __has_include(<AL/alext.h>)
		#include <AL/alext.h>
	#endif
#endif
#ifndef TERRA_EFX
	#define TERRA_EFX 0
#endif
