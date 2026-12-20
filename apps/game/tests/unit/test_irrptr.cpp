// Terraverse
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 numzero, Lobachevskiy Vitaliy <numzer0@yandex.ru>

#include "tests/unit/unit.h"

#include "src/engine/platform/base/exceptions.h"
#include "irr_ptr.h"
#include "IReferenceCounted.h"

////////////////////////////////////////////////////////////////////////////////

#define CHECK_REFERENCE_COUNT(object, value, info)                                       \
	CHECK_MESSAGE((object)->getReferenceCount() == value,                            \
			info "Reference count is ", (object)->getReferenceCount(),       \
			" instead of " #value)

TEST_CASE("IrrPtr: grabs and drops follow copies, moves and release")
{
	IReferenceCounted *obj = new IReferenceCounted(); // RC=1
	obj->grab();
	CHECK_REFERENCE_COUNT(obj, 2, "Pre-condition failed: ");
	{
		irr_ptr<IReferenceCounted> p1{obj}; // move semantics
		CHECK(p1.get() == obj);
		CHECK_REFERENCE_COUNT(obj, 2, );

		irr_ptr<IReferenceCounted> p2{p1}; // copy ctor
		CHECK(p1.get() == obj);
		CHECK(p2.get() == obj);
		CHECK_REFERENCE_COUNT(obj, 3, );

		irr_ptr<IReferenceCounted> p3{std::move(p1)}; // move ctor
		CHECK(p1.get() == nullptr);
		CHECK(p3.get() == obj);
		CHECK_REFERENCE_COUNT(obj, 3, );

		p1 = std::move(p2); // move assignment
		CHECK(p1.get() == obj);
		CHECK(p2.get() == nullptr);
		CHECK_REFERENCE_COUNT(obj, 3, );

		p2 = p3; // copy assignment
		CHECK(p2.get() == obj);
		CHECK(p3.get() == obj);
		CHECK_REFERENCE_COUNT(obj, 4, );

		p1.release();
		CHECK(p1.get() == nullptr);
		CHECK_REFERENCE_COUNT(obj, 4, );
	}
	CHECK_REFERENCE_COUNT(obj, 2, );
	obj->drop();
	CHECK_MESSAGE(obj->drop(), "Dropping failed: reference count is ",
			obj->getReferenceCount());
}

#if defined(__clang__) || defined(__GNUC__)
	#pragma GCC diagnostic push
	#if __clang_major__ >= 7
		#pragma GCC diagnostic ignored "-Wself-assign-overloaded"
	#endif
	#if defined(__clang__) || __GNUC__ >= 13
		#pragma GCC diagnostic ignored "-Wself-move"
	#endif
#endif

TEST_CASE("IrrPtr: assigning to itself changes nothing")
{
	irr_ptr<IReferenceCounted> p1{new IReferenceCounted()};
	CHECK(p1);
	CHECK_REFERENCE_COUNT(p1, 1, );
	p1 = p1;
	CHECK(p1);
	CHECK_REFERENCE_COUNT(p1, 1, );
	p1 = std::move(p1);
	CHECK(p1);
	CHECK_REFERENCE_COUNT(p1, 1, );
}

TEST_CASE("IrrPtr: null pointers copy, move and assign")
{
	// In the case of an error, it will probably crash with SEGV.
	// Nevertheless, CHECKs are used to catch possible corner cases.
	irr_ptr<IReferenceCounted> p1{new IReferenceCounted()};
	CHECK(p1);
	irr_ptr<IReferenceCounted> p2;
	CHECK(!p2);
	irr_ptr<IReferenceCounted> p3{p2};
	CHECK(!p2);
	CHECK(!p3);
	irr_ptr<IReferenceCounted> p4{std::move(p2)};
	CHECK(!p2);
	CHECK(!p4);
	p2 = p2;
	CHECK(!p2);
	p2 = std::move(p2);
	CHECK(!p2);
	p3 = p2;
	CHECK(!p2);
	CHECK(!p3);
	p3 = std::move(p2);
	CHECK(!p2);
	CHECK(!p3);
}

#if defined(__clang__) || defined(__GNUC__)
	#pragma GCC diagnostic pop
#endif
