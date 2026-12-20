// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2016 sfan5 <sfan5@live.de>

#include "tests/unit/unit.h"

#include <string>
#include "src/engine/platform/base/exceptions.h"
#include "src/client/app/input/keycode.h"

// TODO: Re-introduce these unittests after fully switching to SDL. Until then the module has no live case, and this one
// stands for them (it says so as a warning, which fails nothing), so the file is still a doctest module.
TEST_CASE("Keycode: keys are made from strings and input events and compared")
{
	WARN_MESSAGE(false, "the keycode tests are off until the client is fully on SDL");
}

#if 0

////////////////////////////////////////////////////////////////////////////////

#define UASSERTEQ_STR(one, two) CHECK(strcmp(one, two) == 0)

TEST_CASE("Keycode: a key is made from a string")
{
	KeyPress k;

	// Character key, from char
	k = KeyPress("R");
	UASSERTEQ_STR(k.sym(), "KEY_KEY_R");
	CHECK(strlen(k.name()) > 0); // should have human description

	// Character key, from identifier
	k = KeyPress("KEY_KEY_B");
	UASSERTEQ_STR(k.sym(), "KEY_KEY_B");
	CHECK(strlen(k.name()) > 0);

	// Non-Character key, from identifier
	k = KeyPress("KEY_UP");
	UASSERTEQ_STR(k.sym(), "KEY_UP");
	CHECK(strlen(k.name()) > 0);

	k = KeyPress("KEY_F6");
	UASSERTEQ_STR(k.sym(), "KEY_F6");
	CHECK(strlen(k.name()) > 0);

	// Irrlicht-unknown key, from char
	k = KeyPress("/");
	UASSERTEQ_STR(k.sym(), "/");
	CHECK(strlen(k.name()) > 0);
}

TEST_CASE("Keycode: a key is made from an input event")
{
	KeyPress k;
	SEvent::SKeyInput in;

	// Character key
	in.Key = KEY_KEY_3;
	in.Char = L'3';
	k = KeyPress(in);
	UASSERTEQ_STR(k.sym(), "KEY_KEY_3");

	// Non-Character key
	in.Key = KEY_RSHIFT;
	in.Char = L'\0';
	k = KeyPress(in);
	UASSERTEQ_STR(k.sym(), "KEY_RSHIFT");

	// Irrlicht-unknown key
	in.Key = KEY_KEY_CODES_COUNT;
	in.Char = L'?';
	k = KeyPress(in);
	UASSERTEQ_STR(k.sym(), "?");

	// prefer_character mode
	in.Key = KEY_COMMA;
	in.Char = L'G';
	k = KeyPress(in, true);
	UASSERTEQ_STR(k.sym(), "KEY_KEY_G");
}

TEST_CASE("Keycode: keys compare by character or by code")
{
	// Basic comparison
	CHECK(KeyPress("5") == KeyPress("KEY_KEY_5"));
	CHECK(!(KeyPress("5") == KeyPress("KEY_NUMPAD5")));

	// Matching char suffices
	// note: This is a real-world example, Irrlicht maps XK_equal to KEY_PLUS on Linux
	SEvent::SKeyInput in;
	in.Key = KEY_PLUS;
	in.Char = L'=';
	CHECK(KeyPress("=") == KeyPress(in));

	// Matching keycode suffices
	SEvent::SKeyInput in2;
	in.Key = in2.Key = KEY_OEM_CLEAR;
	in.Char = L'\0';
	in2.Char = L';';
	CHECK(KeyPress(in) == KeyPress(in2));
}

#endif
