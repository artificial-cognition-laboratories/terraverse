// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

// A 16-bit number on a stream, big end first: the one definition the engine's serialize.h and the
// libraries that save things both use.
#pragma once

#include "library/platform/base/exceptions.h"
#include "library/platform/base/irrlichttypes.h"
#include <istream>
#include <ostream>

inline u16 readU16(std::istream &is)
{
	char buf[2] = {0};
	is.read(buf, sizeof(buf));
	if (is.eof())
		throw SerializationError("EOF");
	return u16((u8(buf[0]) << 8) | u8(buf[1]));
}

inline void writeU16(std::ostream &os, u16 val)
{
	const char buf[2] = { char((val >> 8) & 0xFF), char(val & 0xFF) };
	os.write(buf, sizeof(buf));
}
