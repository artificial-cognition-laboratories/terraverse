// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic BLOT <loic.blot@unix-experience.fr>

#include "tests/unit/unit.h"

#include "tests/unit/mock_activeobject.h"

TEST_CASE("ActiveObject: an object's id can be read and set")
{
	MockActiveObject ao(44);
	CHECK(ao.getId() == 44);

	ao.setId(558);
	CHECK(ao.getId() == 558);
}
