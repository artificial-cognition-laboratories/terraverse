// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2013 celeron55, Perttu Ahola <celeron55@gmail.com>

// The base of the engine's exceptions, and the one a read of bytes throws when they're not what they
// should be. Here so a library can throw what the engine already catches (src/engine/platform/base/exceptions.h
// has the rest).
#pragma once

#include <exception>
#include <string>

class BaseException : public std::exception
{
public:
	BaseException(const std::string &s) noexcept: m_s(s) {}
	~BaseException() throw() = default;

	virtual const char * what() const noexcept
	{
		return m_s.c_str();
	}

	BaseException &append(const std::string &what)
	{
		m_s.append(what);
		return *this;
	}
protected:
	std::string m_s;
};

class SerializationError : public BaseException {
public:
	SerializationError(const std::string &s): BaseException(s) {}
};
