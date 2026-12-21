// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2010-2013 celeron55, Perttu Ahola <celeron55@gmail.com>

// 8, 16 and 32-bit numbers on a stream, big end first: the one definition the engine's serialize.h
// and the libraries that save things (shape, fill, the plants a block keeps) all use.
#pragma once

#include "library/platform/base/exceptions.h"
#include "library/platform/base/irrlichttypes.h"
#include <istream>
#include <ostream>
#include <string>
#include <string_view>

namespace stream_detail {
// Reads n bytes of a number, big end first
inline u32 read(std::istream &is, int n)
{
	char buf[4] = {0};
	is.read(buf, n);
	if (is.eof())
		throw SerializationError("EOF");
	u32 v = 0;
	for (int i = 0; i < n; i++)
		v = (v << 8) | u8(buf[i]);
	return v;
}
inline void write(std::ostream &os, u32 val, int n)
{
	char buf[4];
	for (int i = 0; i < n; i++)
		buf[i] = char((val >> (8 * (n - 1 - i))) & 0xFF);
	os.write(buf, n);
}
} // namespace stream_detail

inline u8 readU8(std::istream &is) { return u8(stream_detail::read(is, 1)); }
inline u16 readU16(std::istream &is) { return u16(stream_detail::read(is, 2)); }
inline u32 readU32(std::istream &is) { return stream_detail::read(is, 4); }
inline void writeU8(std::ostream &os, u8 v) { stream_detail::write(os, v, 1); }
inline void writeU16(std::ostream &os, u16 v) { stream_detail::write(os, v, 2); }
inline void writeU32(std::ostream &os, u32 v) { stream_detail::write(os, v, 4); }

// A string with its length, 16 bits, as the first two bytes
inline std::string serializeString16(std::string_view plain)
{
	if (plain.size() > 0xFFFF)
		throw SerializationError("String too long for serializeString16");
	char buf[2] = { char((plain.size() >> 8) & 0xFF), char(plain.size() & 0xFF) };
	std::string s(buf, 2);
	s.append(plain);
	return s;
}

inline std::string deSerializeString16(std::istream &is)
{
	char buf[2];
	is.read(buf, 2);
	if (is.gcount() != 2)
		throw SerializationError("deSerializeString16: size not read");
	const size_t size = (size_t(u8(buf[0])) << 8) | u8(buf[1]);
	std::string s(size, '\0');
	if (size == 0)
		return s;
	is.read(&s[0], size);
	if (size_t(is.gcount()) != size)
		throw SerializationError("deSerializeString16: truncated");
	return s;
}
