// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include "library/platform/base/irrlichttypes.h"
#include "library/platform/trace/trace.h"
#include <IVideoDriver.h>
#include <algorithm>
#include <cstddef>

namespace plants {

// A buffer on the GPU the plants' shader reads or writes, grown as it's needed (sprint 160: out of GpuDraw, which held
// each as an id and a length side by side). Its owner frees it.
struct GpuBuffer
{
	u32 id = 0;
	size_t bytes = 0;

	// At least `wanted` long: made anew, twice as long, when it isn't (what it held is gone: none's read before it's
	// written, the counts and what's wanted are zeroed by the shader's first pass)
	void ensure(video::IVideoDriver *driver, size_t wanted)
	{
		if (id && bytes >= wanted)
			return;
		TF_ZONE("Plants: a buffer grown");
		if (id)
			driver->removeGpuBuffer(id);
		bytes = std::max(wanted, bytes * 2);
		id = driver->addGpuBuffer(bytes, video::IVideoDriver::E_GPU_BUFFER_START::Undefined);
	}

	void free(video::IVideoDriver *driver)
	{
		if (id)
			driver->removeGpuBuffer(id);
		id = 0;
		bytes = 0;
	}
};

} // namespace plants
