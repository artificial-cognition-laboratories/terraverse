#pragma once

#include "IReferenceCounted.h"
#include "irrTypes.h"
#include "EHardwareBufferFlags.h"

namespace scene
{

struct HWBuffer : public virtual IReferenceCounted {
	enum class Type
	{
		VERTEX,
		INDEX,
		WEIGHT,
	};
	/// Type of the buffer for faster type checks than dynamic_cast
	virtual Type getBufferType() const = 0;

	/// Size of one element in bytes
	virtual u32 getElementSize() const = 0;
	/// Number of elements in the buffer
	virtual u32 getCount() const = 0;
	/// Pointer to the buffer data
	virtual const void *getData() const = 0;

	// Terraverse: whether the driver may let its copy on the card go while unused, to upload it again when drawn. Not
	// once its own copy's been let go (a far tile's, a map block's: on the card alone): uploaded again it would be from
	// nothing, and drawn as whatever the card's memory held (sprint 153)
	virtual bool reloadable() const { return true; }

	/// Get the currently used ID for identification of changes. Should be used only by driver.
	u32 getChangedID() const { return ChangedID; }

	/// Marks the buffer as changed, so that hardware buffers are reloaded
	void setDirty();

	//! hardware mapping hint
	E_HARDWARE_MAPPING MappingHint = EHM_NEVER;
	//! link back to driver specific buffer info
	mutable void *Link = nullptr;

private:

	u32 ChangedID = 1;
	static constexpr bool DEBUG = false;
};

} // end namespace scene
